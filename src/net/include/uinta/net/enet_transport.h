#ifndef SRC_NET_INCLUDE_UINTA_NET_ENET_TRANSPORT_H_
#define SRC_NET_INCLUDE_UINTA_NET_ENET_TRANSPORT_H_

#include <memory>
#include <string>

#include "uinta/net/transport.h"
#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

// Connects programs over UDP. Traffic is neither encrypted nor authenticated, so don't expose a server to the internet.
//
// Everything happens in `poll()` and `flush()`, including acknowledgements and timeouts, so poll regularly even when
// idle. The time passed to `poll()` is ignored, because ENet has its own clock.
//
// To shut down, disconnect every peer and `flush()` before destroying the transport. Otherwise, the other side waits
// for a timeout. Messages sent just before that can be lost: to be sure that they arrive, keep polling for a moment
// first.
class EnetTransport : public Transport {
 public:
  // Port 0 picks a free one, which `port()` returns. Only programs on this machine can connect by default. Pass
  // "0.0.0.0" to accept connections on every network interface.
  [[nodiscard]] static StatusOr<std::unique_ptr<EnetTransport>> listen(
      u16 port, const TransportConfig& = {}, const std::string& address = "127.0.0.1") noexcept;

  // `address` is an IPv4 address, because looking up a hostname could block. An error means that the attempt couldn't
  // start. Its outcome arrives as an event from `poll()`.
  [[nodiscard]] static StatusOr<std::unique_ptr<EnetTransport>> connect(const std::string& address, u16 port,
                                                                        const TransportConfig& = {}) noexcept;

  // The port that a server listens on. Zero for clients.
  [[nodiscard]] virtual u16 port() const noexcept = 0;
};

}  // namespace uinta

#endif  // SRC_NET_INCLUDE_UINTA_NET_ENET_TRANSPORT_H_
