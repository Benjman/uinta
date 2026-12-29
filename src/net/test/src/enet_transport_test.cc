#include "uinta/net/enet_transport.h"

#include <arpa/inet.h>
#include <gtest/gtest.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <thread>
#include <utility>
#include <vector>

#include "uinta/types.h"

// Behavior specific to ENet. `transport_test.cc` covers what every transport shares.

namespace uinta {
namespace {

using Type = NetEvent::Type;

constexpr std::array<u8, 3> Payload = {1, 2, 3};

// Short enough for a test to wait for.
TransportConfig fastTimeouts() { return {.minTimeout = 0.1, .maxTimeout = 0.3}; }

std::unique_ptr<EnetTransport> listen(const TransportConfig& config = {}) {
  auto server = EnetTransport::listen(0, config);
  EXPECT_TRUE(server.ok()) << server.status();
  return *std::move(server);
}

std::unique_ptr<EnetTransport> connect(const Transport& server, const TransportConfig& config = {}) {
  auto client = EnetTransport::connect("127.0.0.1", dynamic_cast<const EnetTransport&>(server).port(), config);
  EXPECT_TRUE(client.ok()) << client.status();
  return *std::move(client);
}

// Polls every transport until the first one returns an event, and returns a copy without its payload. Other transports'
// events are ignored.
NetEvent next(const std::vector<Transport*>& transports) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
  while (std::chrono::steady_clock::now() < deadline) {
    const auto events = transports.front()->poll(0);
    if (!events.empty()) {
      EXPECT_EQ(1, events.size());
      auto event = events.front();
      event.payload = {};
      return event;
    }
    for (size_t i = 1; i < transports.size(); ++i) {
      transports[i]->poll(0);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  ADD_FAILURE() << "No event arrived";
  return {};
}

TEST(EnetTransport, Port) {
  auto server = listen();
  EXPECT_NE(0, server->port());
  EXPECT_EQ(0, connect(*server)->port());
}

TEST(EnetTransport, PortInUse) {
  auto server = listen();
  EXPECT_TRUE(IsUnavailable(EnetTransport::listen(server->port()).status()));
}

TEST(EnetTransport, RejectsInvalidAddress) {
  for (const auto* address : {"", "localhost", "256.0.0.1", "::1"}) {
    EXPECT_TRUE(IsInvalidArgument(EnetTransport::listen(0, {}, address).status())) << address;
    EXPECT_TRUE(IsInvalidArgument(EnetTransport::connect(address, 1).status())) << address;
  }
}

TEST(EnetTransport, RejectsInvalidConfig) {
  const std::vector<TransportConfig> configs = {
      {.maxPeers = std::numeric_limits<u16>::max()},
      {.channels = 0},
      {.channels = 255},
      // ENet would have to split it up.
      {.maxUnreliableSize = 1392},
      {.minTimeout = 0},
      {.minTimeout = 2, .maxTimeout = 1},
      {.minTimeout = std::numeric_limits<time_t>::quiet_NaN()},
      {.maxTimeout = std::numeric_limits<time_t>::infinity()},
  };
  for (size_t i = 0; i < configs.size(); ++i) {
    EXPECT_TRUE(IsInvalidArgument(EnetTransport::listen(0, configs[i]).status())) << i;
  }
}

TEST(EnetTransport, NoServer) {
  // Nothing listens on the port once this server is gone.
  auto server = listen();
  auto client = connect(*server, fastTimeouts());
  server.reset();
  const auto event = next({client.get()});
  EXPECT_EQ(Type::Disconnected, event.type);
  EXPECT_EQ(DisconnectReason::TimedOut, event.reason);
}

TEST(EnetTransport, KilledClientTimesOutAndReconnects) {
  auto config = fastTimeouts();
  config.maxPeers = 1;
  auto server = listen(config);
  auto client = connect(*server, config);
  const auto first = next({server.get(), client.get()});
  ASSERT_EQ(Type::Connected, first.type);

  client.reset();
  const auto lost = next({server.get()});
  EXPECT_EQ(Type::Disconnected, lost.type);
  EXPECT_EQ(DisconnectReason::TimedOut, lost.reason);
  EXPECT_EQ(first.peer, lost.peer);

  client = connect(*server, config);
  const auto second = next({server.get(), client.get()});
  EXPECT_EQ(Type::Connected, second.type);
  EXPECT_NE(first.peer, second.peer);
}

// The shutdown sequence that the header recommends.
TEST(EnetTransport, DisconnectFlushDestroy) {
  for (const auto hasQueuedMessage : {false, true}) {
    auto server = listen();
    auto client = connect(*server);
    const auto peer = next({client.get(), server.get()}).peer;
    server->poll(0);
    if (hasQueuedMessage) {
      ASSERT_TRUE(client->send(peer, 0, Delivery::Reliable, Payload).ok());
    }
    client->disconnect(peer, DisconnectReason::Requested);
    client->flush();
    client.reset();

    // The message might be lost, but the reason must not be.
    auto event = next({server.get()});
    if (event.type == Type::Message) {
      event = next({server.get()});
    }
    EXPECT_EQ(Type::Disconnected, event.type);
    EXPECT_EQ(DisconnectReason::Requested, event.reason);
  }
}

// A full server must keep giving the right reason, rather than run out of the peers it uses to do so.
TEST(EnetTransport, FullServerRejectsManyClients) {
  const TransportConfig config = {.maxPeers = 1};
  auto server = listen(config);
  auto accepted = connect(*server, config);
  ASSERT_EQ(Type::Connected, next({accepted.get(), server.get()}).type);
  for (u32 i = 0; i < 30; ++i) {
    auto rejected = connect(*server, config);
    const auto event = next({rejected.get(), server.get()});
    ASSERT_EQ(Type::Disconnected, event.type) << i;
    ASSERT_EQ(DisconnectReason::ServerFull, event.reason) << i;
    // Lets the acknowledgement through before the socket closes.
    rejected->flush();
    server->poll(0);
  }
}

// Sends random datagrams, some of which start like real ones.
TEST(EnetTransport, IgnoresGarbage) {
  auto server = listen();
  auto client = connect(*server);
  const auto peer = next({client.get(), server.get()}).peer;
  server->poll(0);

  const int socket = ::socket(AF_INET, SOCK_DGRAM, 0);
  ASSERT_GE(socket, 0);
  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_port = htons(server->port());
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  std::mt19937 random(1234);  // NOLINT(bugprone-random-generator-seed): must be reproducible
  for (u32 i = 0; i < 5000; ++i) {
    std::vector<u8> bytes(random() % 128);
    std::ranges::generate(bytes, [&] { return static_cast<u8>(random()); });
    if (bytes.size() > 4 && i % 2 == 0) {
      // The peer id of a new connection, no flags, and a command that exists.
      bytes[0] = 0x0f;
      bytes[1] = 0xff;
      bytes[2] = static_cast<u8>(random() % 14);
    }
    ::sendto(socket, bytes.data(), bytes.size(), 0, reinterpret_cast<const sockaddr*>(&address), sizeof(address));
    if (i % 50 == 0) {
      EXPECT_TRUE(server->poll(0).empty());
    }
  }
  ::close(socket);
  while (!server->poll(0).empty()) {
  }

  ASSERT_TRUE(client->send(peer, 0, Delivery::Reliable, Payload).ok());
  EXPECT_EQ(Type::Message, next({server.get(), client.get()}).type);
}

TEST(EnetTransport, MeasuresRoundTripTime) {
  auto server = listen();
  auto client = connect(*server);
  const auto peer = next({client.get(), server.get()}).peer;
  const auto stats = client->stats(peer);
  EXPECT_GE(stats.roundTripTime, 0);
  EXPECT_LT(stats.roundTripTime, 1);
  EXPECT_EQ(0, stats.packetLoss);
}

}  // namespace
}  // namespace uinta
