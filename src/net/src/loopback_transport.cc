#include "uinta/net/loopback_transport.h"

#include <absl/strings/str_format.h>

#include <algorithm>
#include <cassert>
#include <utility>

namespace uinta {

std::unique_ptr<LoopbackTransport> LoopbackTransport::listen(const TransportConfig& config) noexcept {
  return std::unique_ptr<LoopbackTransport>(new LoopbackTransport(config, config.maxPeers));
}

std::unique_ptr<LoopbackTransport> LoopbackTransport::connect(LoopbackTransport* server,
                                                              const TransportConfig& config) noexcept {
  assert(server && "`server` cannot be null.");
  auto client = std::unique_ptr<LoopbackTransport>(new LoopbackTransport(config, 1));
  auto& clientSlot = client->slots_.front();
  clientSlot.state = Slot::State::Connecting;

  const auto reject = [&](DisconnectReason reason) {
    clientSlot.inbox.push_back({.type = NetEvent::Type::Disconnected, .reason = reason, .payload = {}});
    return std::move(client);
  };

  if (config.protocolId != server->config_.protocolId) {
    return reject(DisconnectReason::ProtocolMismatch);
  }

  const auto serverSlot = std::ranges::find(server->slots_, Slot::State::Free, &Slot::state);
  if (serverSlot == server->slots_.end()) {
    return reject(DisconnectReason::ServerFull);
  }

  serverSlot->state = Slot::State::Connecting;
  serverSlot->remote = client.get();
  serverSlot->remoteIndex = 0;
  serverSlot->inbox.push_back({.type = NetEvent::Type::Connected, .payload = {}});

  clientSlot.remote = server;
  clientSlot.remoteIndex = static_cast<u16>(serverSlot - server->slots_.begin());
  clientSlot.inbox.push_back({.type = NetEvent::Type::Connected, .payload = {}});
  return client;
}

LoopbackTransport::LoopbackTransport(const TransportConfig& config, u16 slotCount) noexcept
    : config_(config), slots_(slotCount) {}

LoopbackTransport::~LoopbackTransport() noexcept {
  for (auto& slot : slots_) {
    unlink(&slot, DisconnectReason::TimedOut);
  }
}

std::span<const NetEvent> LoopbackTransport::poll(time_t /*unused*/) noexcept {
  events_.clear();
  received_.clear();
  for (size_t i = 0; i < slots_.size(); ++i) {
    pollSlot(static_cast<u16>(i));
  }
  return events_;
}

void LoopbackTransport::pollSlot(u16 index) noexcept {
  auto& slot = slots_[index];
  const PeerId peer = {.index = index, .generation = slot.generation};
  u32 messages = 0;

  for (auto& pending : slot.inbox) {
    if (pending.type == NetEvent::Type::Message && ++messages > config_.maxMessagesPerPoll) {
      unlink(&slot, DisconnectReason::Misbehaving);
      pending = {.type = NetEvent::Type::Disconnected, .reason = DisconnectReason::Misbehaving, .payload = {}};
    }

    // Moving a vector keeps its buffer, so payloads stay put even if `received_` reallocates.
    const auto& event = received_.emplace_back(std::move(pending));
    events_.push_back({
        .type = event.type,
        .peer = peer,
        .channel = event.channel,
        .reason = event.reason,
        .payload = event.payload,
    });

    if (event.type == NetEvent::Type::Connected) {
      slot.state = Slot::State::Connected;
    } else if (event.type == NetEvent::Type::Message) {
      slot.stats.bytesReceived += event.payload.size();
    } else {
      release(&slot);
      return;
    }
  }
  slot.inbox.clear();
  slot.inboxSize = 0;
}

Status LoopbackTransport::send(PeerId peer, u8 channel, Delivery delivery, std::span<const u8> payload) noexcept {
  auto* slot = find(peer);
  if (!slot) {
    return NotFoundError(absl::StrFormat("Peer %d (generation %d) is not connected", peer.index, peer.generation));
  }
  if (channel >= config_.channels) {
    return InvalidArgumentError(absl::StrFormat("Channel %d does not exist (channels: %d)", channel, config_.channels));
  }
  const auto maxSize = delivery == Delivery::Reliable ? config_.maxReliableSize : config_.maxUnreliableSize;
  if (payload.size() > maxSize) {
    return InvalidArgumentError(
        absl::StrFormat("Message is too large: %d bytes (maximum: %d)", payload.size(), maxSize));
  }

  // Null if the peer has disconnected but this side hasn't polled since. As on a real network, the message is lost.
  if (!slot->remote) {
    return OkStatus();
  }
  auto& remoteSlot = slot->remote->slots_[slot->remoteIndex];
  if (remoteSlot.inboxSize + payload.size() > config_.maxQueuedSize) {
    close(slot, DisconnectReason::TooSlow);
    return ResourceExhaustedError(absl::StrFormat("Peer %d is too slow and was disconnected", peer.index));
  }
  slot->stats.bytesSent += payload.size();
  remoteSlot.inboxSize += payload.size();
  remoteSlot.inbox.push_back({
      .type = NetEvent::Type::Message,
      .channel = channel,
      .payload = {payload.begin(), payload.end()},
  });
  return OkStatus();
}

void LoopbackTransport::disconnect(PeerId peer, DisconnectReason reason) noexcept {
  if (auto* slot = find(peer)) {
    close(slot, reason);
  }
}

void LoopbackTransport::close(Slot* slot, DisconnectReason reason) noexcept {
  unlink(slot, reason);
  slot->state = Slot::State::Closing;
  slot->inbox.clear();
  slot->inboxSize = 0;
  slot->inbox.push_back({.type = NetEvent::Type::Disconnected, .reason = reason, .payload = {}});
}

PeerStats LoopbackTransport::stats(PeerId peer) const noexcept {
  const auto* slot = find(peer);
  if (!slot) {
    return {};
  }
  auto stats = slot->stats;
  if (slot->remote) {
    stats.bytesQueued = slot->remote->slots_[slot->remoteIndex].inboxSize;
  }
  return stats;
}

LoopbackTransport::Slot* LoopbackTransport::find(PeerId peer) noexcept {
  return const_cast<Slot*>(std::as_const(*this).find(peer));
}

const LoopbackTransport::Slot* LoopbackTransport::find(PeerId peer) const noexcept {
  if (peer.index >= slots_.size()) {
    return nullptr;
  }
  const auto& slot = slots_[peer.index];
  return slot.state == Slot::State::Connected && slot.generation == peer.generation ? &slot : nullptr;
}

void LoopbackTransport::unlink(Slot* slot, DisconnectReason reason) noexcept {
  if (!slot->remote) {
    return;
  }
  auto& remoteSlot = slot->remote->slots_[slot->remoteIndex];
  remoteSlot.inbox.push_back({.type = NetEvent::Type::Disconnected, .reason = reason, .payload = {}});
  remoteSlot.remote = nullptr;
  slot->remote = nullptr;
}

void LoopbackTransport::release(Slot* slot) noexcept {
  // Zero is reserved for ids that never match.
  const auto next = static_cast<u16>(slot->generation + 1);
  *slot = {};
  slot->generation = next == 0 ? 1 : next;
}

}  // namespace uinta
