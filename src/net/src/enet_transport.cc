#include "uinta/net/enet_transport.h"

#include <absl/log/log.h>
#include <absl/strings/str_format.h>
#include <enet/enet.h>

#include <algorithm>
#include <mutex>
#include <utility>
#include <vector>

namespace uinta {
namespace {

// ENet connects a client before the server has decided whether to accept it. The server therefore sends an empty
// message on this channel once it has, and the client reports `Connected` when that arrives. Game channels follow it.
constexpr u8 ControlChannel = 0;
constexpr u8 FirstGameChannel = 1;

// ENet silently ignores connections when it has no peers left. These extra ones let a full server say so, and let peers
// finish disconnecting without taking up room.
constexpr size_t SparePeers = 8;

// Anything larger is split up. See `enet_peer_send()`.
constexpr size_t MaxUnfragmentedSize =
    ENET_HOST_DEFAULT_MTU - sizeof(ENetProtocolHeader) - sizeof(ENetProtocolSendFragment);

// ENet disconnects with a number, and uses zero for timeouts.
u32 encodeReason(DisconnectReason reason) noexcept { return static_cast<u32>(reason) + 1; }

DisconnectReason decodeReason(u32 data) noexcept {
  if (data == 0) {
    return DisconnectReason::TimedOut;
  }
  // The other side chooses this number, so it could be anything.
  return data <= encodeReason(DisconnectReason::TooSlow) ? static_cast<DisconnectReason>(data - 1)
                                                         : DisconnectReason::Requested;
}

// Keeps ENet initialized while any instance exists.
class EnetLibrary {
 public:
  EnetLibrary() noexcept {
    const std::lock_guard lock(mutex_);
    isInitialized_ = users_ > 0 || enet_initialize() == 0;
    if (isInitialized_) {
      ++users_;
    }
  }

  ~EnetLibrary() noexcept {
    const std::lock_guard lock(mutex_);
    if (isInitialized_ && --users_ == 0) {
      enet_deinitialize();
    }
  }

  EnetLibrary(const EnetLibrary&) noexcept = delete;
  EnetLibrary& operator=(const EnetLibrary&) noexcept = delete;
  EnetLibrary(EnetLibrary&&) noexcept = delete;
  EnetLibrary& operator=(EnetLibrary&&) noexcept = delete;

  [[nodiscard]] bool isInitialized() const noexcept { return isInitialized_; }

 private:
  static inline std::mutex mutex_;
  static inline u32 users_ = 0;
  bool isInitialized_ = false;
};

struct PacketDeleter {
  void operator()(ENetPacket* packet) const noexcept { enet_packet_destroy(packet); }
};
using Packet = std::unique_ptr<ENetPacket, PacketDeleter>;

class EnetTransportImpl final : public EnetTransport {
 public:
  explicit EnetTransportImpl(const TransportConfig& config) noexcept : config_(config) {}

  ~EnetTransportImpl() noexcept override {
    if (!host_) {
      return;
    }
    enet_host_flush(host_);
    for (auto& peer : std::span(host_->peers, host_->peerCount)) {
      // Still waiting for acknowledgements before saying goodbye, and there's no more time for that.
      if (peer.state == ENET_PEER_STATE_DISCONNECT_LATER) {
        enet_peer_disconnect_now(&peer, peer.eventData);
      }
    }
    // Frees queued packets, which updates `links_`.
    enet_host_destroy(host_);
  }

  EnetTransportImpl(const EnetTransportImpl&) noexcept = delete;
  EnetTransportImpl& operator=(const EnetTransportImpl&) noexcept = delete;
  EnetTransportImpl(EnetTransportImpl&&) noexcept = delete;
  EnetTransportImpl& operator=(EnetTransportImpl&&) noexcept = delete;

  Status listen(const std::string& address, u16 port) noexcept {
    isServer_ = true;
    return open(address, port);
  }

  Status connect(const std::string& address, u16 port) noexcept { return open(address, port); }

  [[nodiscard]] u16 port() const noexcept override { return isServer_ ? host_->address.port : 0; }

  std::span<const NetEvent> poll(time_t /*unused*/) noexcept override {
    events_.clear();
    received_.clear();
    for (size_t i = 0; i < slots_.size(); ++i) {
      auto& slot = slots_[i];
      slot.messages = 0;
      if (slot.state == Slot::State::Closing) {
        release(static_cast<u16>(i), slot.reason);
      }
    }

    ENetEvent event;
    int result = 0;
    while ((result = enet_host_service(host_, &event, 0)) > 0) {
      switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
          onConnect(event);
          break;
        case ENET_EVENT_TYPE_DISCONNECT:
          if (const auto index = link(event.peer).slot; index != NoSlot) {
            release(index, decodeReason(event.data));
          }
          break;
        case ENET_EVENT_TYPE_RECEIVE:
          onReceive(event);
          break;
        case ENET_EVENT_TYPE_NONE:
          break;
      }
    }
    if (result < 0) {
      // Often temporary, such as when a network interface goes down. Peers time out if it isn't.
      LOG_EVERY_N_SEC(WARNING, 5) << "ENet failed to send or receive";
    }
    return events_;
  }

  Status send(PeerId id, u8 channel, Delivery delivery, std::span<const u8> payload) noexcept override {
    auto* slot = find(id);
    if (!slot) {
      return NotFoundError(absl::StrFormat("Peer %d (generation %d) is not connected", id.index, id.generation));
    }
    if (channel >= config_.channels) {
      return InvalidArgumentError(
          absl::StrFormat("Channel %d does not exist (channels: %d)", channel, config_.channels));
    }
    const auto maxSize = delivery == Delivery::Reliable ? config_.maxReliableSize : config_.maxUnreliableSize;
    if (payload.size() > maxSize) {
      return InvalidArgumentError(
          absl::StrFormat("Message is too large: %d bytes (maximum: %d)", payload.size(), maxSize));
    }
    // The peer has disconnected, but this side hasn't polled since. The message is lost.
    if (slot->peer->state != ENET_PEER_STATE_CONNECTED) {
      return OkStatus();
    }

    auto& queued = link(slot->peer).queued;
    if (queued + payload.size() > config_.maxQueuedSize) {
      // Drops the queue, because waiting for it to arrive is what this avoids.
      enet_peer_disconnect(slot->peer, encodeReason(DisconnectReason::TooSlow));
      close(slot, DisconnectReason::TooSlow);
      return ResourceExhaustedError(absl::StrFormat("Peer %d is too slow and was disconnected", id.index));
    }

    // Without the fragment flag, ENet would send large unreliable messages reliably to a peer that has a small MTU.
    const auto flags =
        delivery == Delivery::Reliable ? ENET_PACKET_FLAG_RELIABLE : ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT;
    Packet packet(enet_packet_create(payload.data(), payload.size(), flags));
    if (!packet || enet_peer_send(slot->peer, FirstGameChannel + channel, packet.get()) < 0) {
      return InternalError(absl::StrFormat("ENet failed to queue a message for peer %d", id.index));
    }
    // ENet owns the packet now, and calls this once it's sent (unreliable) or acknowledged (reliable).
    queued += payload.size();
    packet->userData = &queued;
    packet->freeCallback = [](ENetPacket* freed) { *static_cast<u64*>(freed->userData) -= freed->dataLength; };
    (void)packet.release();
    slot->stats.bytesSent += payload.size();
    return OkStatus();
  }

  void flush() noexcept override { enet_host_flush(host_); }

  void disconnect(PeerId id, DisconnectReason reason) noexcept override {
    if (auto* slot = find(id)) {
      enet_peer_disconnect_later(slot->peer, encodeReason(reason));
      close(slot, reason);
    }
  }

  [[nodiscard]] PeerStats stats(PeerId id) const noexcept override {
    const auto* slot = find(id);
    if (!slot) {
      return {};
    }
    auto stats = slot->stats;
    stats.roundTripTime = slot->peer->roundTripTime / 1000.0;
    stats.packetLoss = static_cast<f32>(slot->peer->packetLoss) / static_cast<f32>(ENET_PEER_PACKET_LOSS_SCALE);
    stats.bytesQueued = links_[slot->peer->incomingPeerID].queued;
    return stats;
  }

 private:
  static constexpr u16 NoSlot = 0xffff;

  // What the game knows as a peer.
  struct Slot {
    enum class State : u8 {
      Free,
      Connecting,  // Clients only: waiting for the server to accept
      Connected,
      Closing,  // Disconnected locally. The next poll reports it
    };

    State state = State::Free;
    u16 generation = 1;
    ENetPeer* peer = nullptr;
    DisconnectReason reason = DisconnectReason::Requested;  // Closing only
    u32 messages = 0;                                       // Received in this poll
    PeerStats stats;
  };

  // One for each ENet peer. ENet peers outlive their slots while they finish disconnecting.
  struct Link {
    u16 slot = NoSlot;
    u64 queued = 0;
  };

  Status open(const std::string& address, u16 port) noexcept {
    if (config_.channels == 0 || config_.channels > ENET_PROTOCOL_MAXIMUM_CHANNEL_COUNT - FirstGameChannel) {
      return InvalidArgumentError(absl::StrFormat("Invalid channel count: %d", config_.channels));
    }
    if (config_.maxPeers > ENET_PROTOCOL_MAXIMUM_PEER_ID - SparePeers) {
      return InvalidArgumentError(absl::StrFormat("Too many peers: %d (maximum: %d)", config_.maxPeers,
                                                  ENET_PROTOCOL_MAXIMUM_PEER_ID - SparePeers));
    }
    if (config_.maxUnreliableSize > MaxUnfragmentedSize) {
      return InvalidArgumentError(absl::StrFormat("Unreliable messages can't be larger than %d bytes (requested: %d)",
                                                  MaxUnfragmentedSize, config_.maxUnreliableSize));
    }
    // Also rejects NaN. The upper limit keeps the conversion to milliseconds in range.
    if (!(config_.minTimeout >= 0.001 && config_.minTimeout <= config_.maxTimeout && config_.maxTimeout <= 3600)) {
      return InvalidArgumentError(
          absl::StrFormat("Invalid timeouts: %f to %f seconds", config_.minTimeout, config_.maxTimeout));
    }
    if (!library_.isInitialized()) {
      return InternalError("Failed to initialize ENet");
    }

    ENetAddress enetAddress = {.host = ENET_HOST_ANY, .port = port};
    if (enet_address_set_host_ip(&enetAddress, address.c_str()) < 0) {
      return InvalidArgumentError(absl::StrFormat("Not an IPv4 address: \"%s\"", address));
    }

    const size_t slotCount = isServer_ ? config_.maxPeers : 1;
    const size_t peerCount = isServer_ ? slotCount + SparePeers : 1;
    host_ = enet_host_create(isServer_ ? &enetAddress : nullptr, peerCount, FirstGameChannel + config_.channels, 0, 0);
    if (!host_) {
      return UnavailableError(isServer_ ? absl::StrFormat("Failed to listen on %s:%d", address, port)
                                        : std::string("Failed to create a socket"));
    }
    const size_t maxSize = std::max(config_.maxReliableSize, config_.maxUnreliableSize);
    host_->maximumPacketSize = maxSize;
    // ENet allocates a whole message when its first fragment arrives, so this limits what a hostile peer can reserve.
    host_->maximumWaitingData = std::max<size_t>(4 * maxSize, 1024 * 1024);
    slots_.resize(slotCount);
    links_.resize(peerCount);

    if (!isServer_) {
      auto* peer = enet_host_connect(host_, &enetAddress, FirstGameChannel + config_.channels, config_.protocolId);
      if (!peer) {
        return InternalError("ENet failed to start connecting");
      }
      setTimeout(peer);
      assign(0, peer, Slot::State::Connecting);
      // Rather than waiting for the first poll.
      enet_host_flush(host_);
    }
    return OkStatus();
  }

  void setTimeout(ENetPeer* peer) const noexcept {
    enet_peer_timeout(peer, 0, static_cast<u32>(config_.minTimeout * 1000),
                      static_cast<u32>(config_.maxTimeout * 1000));
  }

  void onConnect(const ENetEvent& event) noexcept {
    // Clients wait for the server's decision.
    if (!isServer_) {
      return;
    }
    setTimeout(event.peer);
    if (event.data != config_.protocolId) {
      enet_peer_disconnect(event.peer, encodeReason(DisconnectReason::ProtocolMismatch));
      return;
    }
    const auto slot = std::ranges::find(slots_, Slot::State::Free, &Slot::state);
    if (slot == slots_.end()) {
      enet_peer_disconnect(event.peer, encodeReason(DisconnectReason::ServerFull));
      return;
    }
    Packet accept(enet_packet_create(nullptr, 0, ENET_PACKET_FLAG_RELIABLE));
    if (!accept || enet_peer_send(event.peer, ControlChannel, accept.get()) < 0) {
      // Such as a client that asked for no channels.
      enet_peer_disconnect(event.peer, encodeReason(DisconnectReason::Misbehaving));
      return;
    }
    (void)accept.release();
    const auto index = static_cast<u16>(slot - slots_.begin());
    assign(index, event.peer, Slot::State::Connected);
    events_.push_back({.type = NetEvent::Type::Connected, .peer = id(index), .payload = {}});
  }

  void onReceive(const ENetEvent& event) noexcept {
    Packet packet(event.packet);
    const auto index = link(event.peer).slot;
    if (index == NoSlot) {
      return;
    }
    auto& slot = slots_[index];

    // Any message will do, because the channels aren't ordered and a server only sends messages to clients it accepted.
    if (slot.state == Slot::State::Connecting) {
      slot.state = Slot::State::Connected;
      events_.push_back({.type = NetEvent::Type::Connected, .peer = id(index), .payload = {}});
      if (event.channelID == ControlChannel) {
        return;
      }
    }

    if (++slot.messages > config_.maxMessagesPerPoll) {
      enet_peer_disconnect(event.peer, encodeReason(DisconnectReason::Misbehaving));
      release(index, DisconnectReason::Misbehaving);
      return;
    }
    if (event.channelID == ControlChannel) {
      // The accept message, arriving after a game message.
      return;
    }

    slot.stats.bytesReceived += packet->dataLength;
    events_.push_back({
        .type = NetEvent::Type::Message,
        .peer = id(index),
        .channel = static_cast<u8>(event.channelID - FirstGameChannel),
        .payload = {packet->data, packet->dataLength},
    });
    received_.push_back(std::move(packet));
  }

  [[nodiscard]] Link& link(const ENetPeer* peer) noexcept { return links_[peer->incomingPeerID]; }

  [[nodiscard]] PeerId id(u16 index) const noexcept { return {.index = index, .generation = slots_[index].generation}; }

  // Null unless the peer is connected.
  [[nodiscard]] Slot* find(PeerId id) noexcept { return const_cast<Slot*>(std::as_const(*this).find(id)); }

  [[nodiscard]] const Slot* find(PeerId id) const noexcept {
    if (id.index >= slots_.size()) {
      return nullptr;
    }
    const auto& slot = slots_[id.index];
    return slot.state == Slot::State::Connected && slot.generation == id.generation ? &slot : nullptr;
  }

  void assign(u16 index, ENetPeer* peer, Slot::State state) noexcept {
    slots_[index].state = state;
    slots_[index].peer = peer;
    link(peer).slot = index;
  }

  // Separates a slot from its ENet peer. The next poll reports `Disconnected`.
  void close(Slot* slot, DisconnectReason reason) noexcept {
    link(slot->peer).slot = NoSlot;
    slot->peer = nullptr;
    slot->state = Slot::State::Closing;
    slot->reason = reason;
  }

  // Reports `Disconnected` and frees the slot.
  void release(u16 index, DisconnectReason reason) noexcept {
    events_.push_back({.type = NetEvent::Type::Disconnected, .peer = id(index), .reason = reason, .payload = {}});
    auto& slot = slots_[index];
    if (slot.peer) {
      link(slot.peer).slot = NoSlot;
    }
    // Zero is reserved for ids that never match.
    const auto next = static_cast<u16>(slot.generation + 1);
    slot = {};
    slot.generation = next == 0 ? 1 : next;
  }

  const TransportConfig config_;
  bool isServer_ = false;
  const EnetLibrary library_;
  ENetHost* host_ = nullptr;
  std::vector<Slot> slots_;
  std::vector<Link> links_;

  // Results of the last poll. `events_` points into `received_`.
  std::vector<Packet> received_;
  std::vector<NetEvent> events_;
};

}  // namespace

StatusOr<std::unique_ptr<EnetTransport>> EnetTransport::listen(u16 port, const TransportConfig& config,
                                                               const std::string& address) noexcept {
  auto transport = std::make_unique<EnetTransportImpl>(config);
  if (auto status = transport->listen(address, port); !status.ok()) {
    return status;
  }
  return transport;
}

StatusOr<std::unique_ptr<EnetTransport>> EnetTransport::connect(const std::string& address, u16 port,
                                                                const TransportConfig& config) noexcept {
  auto transport = std::make_unique<EnetTransportImpl>(config);
  if (auto status = transport->connect(address, port); !status.ok()) {
    return status;
  }
  return transport;
}

}  // namespace uinta
