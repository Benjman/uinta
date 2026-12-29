#ifndef SRC_NET_INCLUDE_UINTA_NET_TRANSPORT_H_
#define SRC_NET_INCLUDE_UINTA_NET_TRANSPORT_H_

#include <span>

#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

enum class Delivery : u8 {
  Unreliable,  // May be lost. Late messages are dropped, never delivered out of order.
  Reliable,    // Arrives, in order, or the peer is disconnected.
};

enum class DisconnectReason : u8 {
  Requested,
  TimedOut,
  ServerFull,
  ProtocolMismatch,
  Misbehaving,
  TooSlow,  // More was queued for the peer than it could receive
};

// Refers to one connection. The generation stops an old id from matching a new peer in the same slot. A
// default-constructed id never matches a peer.
struct PeerId {
  u16 index = 0;
  u16 generation = 0;

  bool operator==(const PeerId&) const noexcept = default;
};

struct NetEvent {
  enum class Type : u8 { Connected, Disconnected, Message };

  Type type = Type::Message;
  PeerId peer;
  u8 channel = 0;                                         // Message only
  DisconnectReason reason = DisconnectReason::Requested;  // Disconnected only
  std::span<const u8> payload;                            // Message only
};

struct PeerStats {
  time_t roundTripTime = 0;  // Seconds
  f32 packetLoss = 0;        // From 0 to 1
  u64 bytesSent = 0;
  u64 bytesReceived = 0;
  u64 bytesQueued = 0;  // Sent, but not yet known to have arrived
};

// Both ends of a connection should use the same values, apart from `maxPeers`.
struct TransportConfig {
  // Identifies the game. A server rejects clients that have a different one.
  u32 protocolId = 0;

  // Ignored by clients, which only ever have one peer.
  u16 maxPeers = 8;

  // Messages are ordered within a channel, not across channels.
  u8 channels = 2;

  // Small enough for one packet. ENet would send anything larger reliably, in fragments.
  u32 maxUnreliableSize = 1200;
  u32 maxReliableSize = 256 * 1024;

  // A peer that has more messages than this waiting in one poll is disconnected as `Misbehaving`.
  u32 maxMessagesPerPoll = 256;

  // A peer that has more bytes than this queued is disconnected as `TooSlow`. Otherwise, reliable messages to a peer
  // that can't keep up would use more and more memory.
  u32 maxQueuedSize = 1024 * 1024;

  // Seconds without a response before a peer is disconnected as `TimedOut`. It can happen at any point between the two,
  // depending on the quality of the connection. In-process transports ignore them.
  time_t minTimeout = 5;
  time_t maxTimeout = 30;
};

// Moves messages between this program and its peers. Servers have many peers, and clients have one.
//
// Peers are learned from `Connected` events. Each one is followed by exactly one `Disconnected`, whichever side ended
// the connection. A client whose connection attempt fails gets `Disconnected` without `Connected`.
class Transport {
 public:
  Transport() noexcept = default;
  virtual ~Transport() noexcept = default;
  Transport(const Transport&) noexcept = delete;
  Transport& operator=(const Transport&) noexcept = delete;
  Transport(Transport&&) noexcept = delete;
  Transport& operator=(Transport&&) noexcept = delete;

  // Receives everything available without blocking. Events and payloads stay valid until the next call. A peer's id
  // stops working once the call that returns its `Disconnected` event is made.
  virtual std::span<const NetEvent> poll(time_t now) noexcept = 0;

  // Queues a message. The payload is copied. Fails if the peer isn't connected, the channel doesn't exist, or the
  // payload is too large for its delivery type. Also fails, and disconnects the peer, if it exceeds `maxQueuedSize`.
  virtual Status send(PeerId, u8 channel, Delivery, std::span<const u8> payload) noexcept = 0;

  // Sends everything queued now, rather than at the next poll.
  virtual void flush() noexcept = 0;

  // Ends a connection. The id stops working immediately, and the next poll returns `Disconnected`. Reliable messages
  // that are already queued still reach the peer first. Unread messages from the peer are discarded. Does nothing if
  // the peer isn't connected.
  virtual void disconnect(PeerId, DisconnectReason) noexcept = 0;

  // All zeros if the peer isn't connected.
  [[nodiscard]] virtual PeerStats stats(PeerId) const noexcept = 0;
};

}  // namespace uinta

#endif  // SRC_NET_INCLUDE_UINTA_NET_TRANSPORT_H_
