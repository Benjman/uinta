#ifndef SRC_NET_INCLUDE_UINTA_NET_LOOPBACK_TRANSPORT_H_
#define SRC_NET_INCLUDE_UINTA_NET_LOOPBACK_TRANSPORT_H_

#include <memory>
#include <span>
#include <vector>

#include "uinta/net/transport.h"
#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

// Connects a server and its clients within one process, for single-player and tests. Messages arrive at the receiver's
// next poll, never during `send()`, and none are lost.
//
// Connected transports refer to each other, so they must all be used from the same thread. They can be destroyed in
// any order. Destroying one without disconnecting looks like a timeout to its peers.
class LoopbackTransport final : public Transport {
 public:
  [[nodiscard]] static std::unique_ptr<LoopbackTransport> listen(const TransportConfig& = {}) noexcept;

  // As with a real connection, the outcome arrives as an event from the client's `poll()`.
  [[nodiscard]] static std::unique_ptr<LoopbackTransport> connect(LoopbackTransport* server,
                                                                  const TransportConfig& = {}) noexcept;

  ~LoopbackTransport() noexcept override;
  LoopbackTransport(const LoopbackTransport&) noexcept = delete;
  LoopbackTransport& operator=(const LoopbackTransport&) noexcept = delete;
  LoopbackTransport(LoopbackTransport&&) noexcept = delete;
  LoopbackTransport& operator=(LoopbackTransport&&) noexcept = delete;

  std::span<const NetEvent> poll(time_t now) noexcept override;

  Status send(PeerId, u8 channel, Delivery, std::span<const u8> payload) noexcept override;

  // Does nothing, because sent messages are already waiting at the receiver.
  void flush() noexcept override {}

  void disconnect(PeerId, DisconnectReason) noexcept override;

  // Round-trip time and packet loss are always zero.
  [[nodiscard]] PeerStats stats(PeerId) const noexcept override;

 private:
  // An event waiting for the next poll.
  struct Pending {
    NetEvent::Type type = NetEvent::Type::Message;
    u8 channel = 0;
    DisconnectReason reason = DisconnectReason::Requested;
    std::vector<u8> payload;
  };

  struct Slot {
    enum class State : u8 {
      Free,
      Connecting,  // `Connected` or a rejection is in the inbox
      Connected,
      Closing,  // Disconnected locally. `Disconnected` is in the inbox
    };

    State state = State::Free;
    u16 generation = 1;
    // The other end. Null once either side has disconnected.
    LoopbackTransport* remote = nullptr;
    u16 remoteIndex = 0;
    std::vector<Pending> inbox;
    u64 inboxSize = 0;  // Total payload bytes in the inbox
    PeerStats stats;
  };

  LoopbackTransport(const TransportConfig&, u16 slotCount) noexcept;

  // Null unless the peer is connected.
  [[nodiscard]] Slot* find(PeerId) noexcept;
  [[nodiscard]] const Slot* find(PeerId) const noexcept;

  // Tells the other end that the connection is over, if it doesn't know yet.
  static void unlink(Slot*, DisconnectReason) noexcept;

  static void close(Slot*, DisconnectReason) noexcept;

  static void release(Slot*) noexcept;

  void pollSlot(u16 index) noexcept;

  const TransportConfig config_;
  std::vector<Slot> slots_;

  // Results of the last poll. `events_` points into the payloads of `received_`.
  std::vector<Pending> received_;
  std::vector<NetEvent> events_;
};

}  // namespace uinta

#endif  // SRC_NET_INCLUDE_UINTA_NET_LOOPBACK_TRANSPORT_H_
