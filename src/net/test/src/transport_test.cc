#include "uinta/net/transport.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "uinta/net/enet_transport.h"
#include "uinta/net/loopback_transport.h"
#include "uinta/types.h"

// Behavior that every transport shares. Tests wait for results with `pump()`, because a real connection takes several
// polls to deliver anything. To cover another transport, add it to `INSTANTIATE_TEST_SUITE_P`.

namespace uinta {
namespace {

using Type = NetEvent::Type;

std::span<const u8> asBytes(std::string_view string) {
  return {reinterpret_cast<const u8*>(string.data()), string.size()};
}

// Creates one server, and clients that connect to it.
class Network {
 public:
  virtual ~Network() = default;
  virtual std::unique_ptr<Transport> listen(const TransportConfig&) = 0;
  virtual std::unique_ptr<Transport> connect(const TransportConfig&) = 0;

  // Called between polls. Returns false when it's time to give up.
  virtual bool wait() = 0;
};

class LoopbackNetwork final : public Network {
 public:
  std::unique_ptr<Transport> listen(const TransportConfig& config) override {
    auto server = LoopbackTransport::listen(config);
    server_ = server.get();
    return server;
  }

  std::unique_ptr<Transport> connect(const TransportConfig& config) override {
    return LoopbackTransport::connect(server_, config);
  }

  bool wait() override { return ++polls_ < 1000; }

 private:
  LoopbackTransport* server_ = nullptr;
  u32 polls_ = 0;
};

class EnetNetwork final : public Network {
 public:
  std::unique_ptr<Transport> listen(const TransportConfig& config) override {
    auto server = EnetTransport::listen(0, config);
    EXPECT_TRUE(server.ok()) << server.status();
    port_ = (*server)->port();
    return *std::move(server);
  }

  std::unique_ptr<Transport> connect(const TransportConfig& config) override {
    auto client = EnetTransport::connect("127.0.0.1", port_, config);
    EXPECT_TRUE(client.ok()) << client.status();
    return *std::move(client);
  }

  bool wait() override {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return std::chrono::steady_clock::now() < deadline_;
  }

 private:
  u16 port_ = 0;
  // Less than the time limit in CMake, so that a failure says what went wrong.
  const std::chrono::steady_clock::time_point deadline_ =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
};

// Keeps a copy of everything that its transport receives.
struct Endpoint {
  struct Event {
    Type type;
    PeerId peer;
    u8 channel;
    DisconnectReason reason;
    std::string payload;
  };

  std::unique_ptr<Transport> transport;
  std::vector<Event> events;

  void poll(time_t now) {
    for (const auto& event : transport->poll(now)) {
      events.push_back({event.type, event.peer, event.channel, event.reason,
                        std::string(event.payload.begin(), event.payload.end())});
    }
  }

  [[nodiscard]] size_t count(Type type) const {
    return static_cast<size_t>(std::ranges::count(events, type, &Event::type));
  }

  [[nodiscard]] std::optional<Event> last(Type type) const {
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
      if (it->type == type) {
        return *it;
      }
    }
    return std::nullopt;
  }

  // The most recently connected peer.
  [[nodiscard]] PeerId peer() const {
    const auto event = last(Type::Connected);
    return event ? event->peer : PeerId{};
  }

  [[nodiscard]] std::vector<std::string> messages() const {
    std::vector<std::string> result;
    for (const auto& event : events) {
      if (event.type == Type::Message) {
        result.push_back(event.payload);
      }
    }
    return result;
  }
};

struct NetworkParam {
  std::string name;
  std::function<std::unique_ptr<Network>()> create;
};

class TransportTest : public testing::TestWithParam<NetworkParam> {
 protected:
  void listen() { server_.transport = network_->listen(config_); }

  Endpoint* addClient() { return addClient(config_); }

  Endpoint* addClient(const TransportConfig& config) {
    clients_.push_back(std::make_unique<Endpoint>());
    clients_.back()->transport = network_->connect(config);
    return clients_.back().get();
  }

  // Adds a client and waits until both sides have connected.
  Endpoint* join() {
    const auto connected = server_.count(Type::Connected);
    auto* client = addClient();
    EXPECT_TRUE(
        pump([&] { return client->count(Type::Connected) == 1 && server_.count(Type::Connected) == connected + 1; }));
    return client;
  }

  // Polls everything until `isDone`. Returns false if that doesn't happen.
  bool pump(const std::function<bool()>& isDone) {
    while (!isDone()) {
      if (!network_->wait()) {
        return false;
      }
      now_ += 0.01;
      server_.poll(now_);
      for (auto& client : clients_) {
        client->poll(now_);
      }
    }
    return true;
  }

  std::unique_ptr<Network> network_ = GetParam().create();
  TransportConfig config_;
  Endpoint server_;
  std::vector<std::unique_ptr<Endpoint>> clients_;
  time_t now_ = 0;
};

TEST_P(TransportTest, Connects) {
  listen();
  auto* client = join();
  EXPECT_EQ(1, client->events.size());
  EXPECT_EQ(1, server_.events.size());
  EXPECT_NE(PeerId{}, client->peer());
  EXPECT_NE(PeerId{}, server_.peer());
}

TEST_P(TransportTest, DeliversBothTypesInBothDirections) {
  listen();
  auto* client = join();
  for (const auto delivery : {Delivery::Reliable, Delivery::Unreliable}) {
    const auto channel = static_cast<u8>(delivery == Delivery::Reliable ? 0 : 1);
    const auto expected = server_.count(Type::Message) + 1;
    ASSERT_TRUE(client->transport->send(client->peer(), channel, delivery, asBytes("up")).ok());
    ASSERT_TRUE(server_.transport->send(server_.peer(), channel, delivery, asBytes("down")).ok());
    ASSERT_TRUE(
        pump([&] { return server_.count(Type::Message) == expected && client->count(Type::Message) == expected; }));

    const auto up = server_.last(Type::Message);
    EXPECT_EQ("up", up->payload);
    EXPECT_EQ(channel, up->channel);
    EXPECT_EQ(server_.peer(), up->peer);

    const auto down = client->last(Type::Message);
    EXPECT_EQ("down", down->payload);
    EXPECT_EQ(channel, down->channel);
    EXPECT_EQ(client->peer(), down->peer);
  }
}

TEST_P(TransportTest, ReliableMessagesStayInOrder) {
  listen();
  auto* client = join();
  std::vector<std::string> expected;
  for (u32 i = 0; i < 100; ++i) {
    expected.push_back(std::to_string(i));
    ASSERT_TRUE(client->transport->send(client->peer(), 0, Delivery::Reliable, asBytes(expected.back())).ok());
  }
  EXPECT_TRUE(pump([&] { return server_.count(Type::Message) == expected.size(); }));
  EXPECT_EQ(expected, server_.messages());
}

TEST_P(TransportTest, CopiesPayload) {
  listen();
  auto* client = join();
  std::string payload = "before";
  ASSERT_TRUE(client->transport->send(client->peer(), 0, Delivery::Reliable, asBytes(payload)).ok());
  payload = "after!";
  ASSERT_TRUE(pump([&] { return server_.count(Type::Message) == 1; }));
  EXPECT_EQ("before", server_.messages().front());
}

TEST_P(TransportTest, DeliversEmptyMessage) {
  listen();
  auto* client = join();
  ASSERT_TRUE(client->transport->send(client->peer(), 0, Delivery::Reliable, {}).ok());
  ASSERT_TRUE(pump([&] { return server_.count(Type::Message) == 1; }));
  EXPECT_EQ("", server_.messages().front());
}

TEST_P(TransportTest, EnforcesSizeLimits) {
  listen();
  auto* client = join();
  for (const auto delivery : {Delivery::Reliable, Delivery::Unreliable}) {
    const auto limit = delivery == Delivery::Reliable ? config_.maxReliableSize : config_.maxUnreliableSize;
    const auto received = server_.count(Type::Message);
    const std::string payload(limit + 1, 'x');
    EXPECT_TRUE(IsInvalidArgument(client->transport->send(client->peer(), 0, delivery, asBytes(payload))));
    const auto largest = std::string_view(payload).substr(1);
    ASSERT_TRUE(client->transport->send(client->peer(), 0, delivery, asBytes(largest)).ok());
    ASSERT_TRUE(pump([&] { return server_.count(Type::Message) == received + 1; }));
    EXPECT_EQ(largest, server_.last(Type::Message)->payload);
  }
}

TEST_P(TransportTest, RejectsUnknownChannel) {
  listen();
  auto* client = join();
  EXPECT_TRUE(
      IsInvalidArgument(client->transport->send(client->peer(), config_.channels, Delivery::Reliable, asBytes("x"))));
}

TEST_P(TransportTest, KeepsClientsSeparate) {
  listen();
  auto* first = join();
  const auto firstPeer = server_.peer();
  auto* second = join();
  const auto secondPeer = server_.peer();
  EXPECT_NE(firstPeer, secondPeer);

  ASSERT_TRUE(server_.transport->send(firstPeer, 0, Delivery::Reliable, asBytes("one")).ok());
  ASSERT_TRUE(server_.transport->send(secondPeer, 0, Delivery::Reliable, asBytes("two")).ok());
  ASSERT_TRUE(second->transport->send(second->peer(), 0, Delivery::Reliable, asBytes("hello")).ok());
  ASSERT_TRUE(pump([&] {
    return first->count(Type::Message) == 1 && second->count(Type::Message) == 1 && server_.count(Type::Message) == 1;
  }));
  EXPECT_EQ("one", first->messages().front());
  EXPECT_EQ("two", second->messages().front());
  EXPECT_EQ(secondPeer, server_.last(Type::Message)->peer);
}

TEST_P(TransportTest, ClientDisconnects) {
  listen();
  auto* client = join();
  client->transport->disconnect(client->peer(), DisconnectReason::Requested);
  ASSERT_TRUE(pump([&] { return client->count(Type::Disconnected) == 1 && server_.count(Type::Disconnected) == 1; }));
  EXPECT_EQ(DisconnectReason::Requested, client->last(Type::Disconnected)->reason);
  EXPECT_EQ(DisconnectReason::Requested, server_.last(Type::Disconnected)->reason);
  EXPECT_EQ(server_.peer(), server_.last(Type::Disconnected)->peer);
}

TEST_P(TransportTest, ServerDisconnectsAfterQueuedMessage) {
  listen();
  auto* client = join();
  ASSERT_TRUE(server_.transport->send(server_.peer(), 0, Delivery::Reliable, asBytes("bye")).ok());
  server_.transport->disconnect(server_.peer(), DisconnectReason::Misbehaving);
  ASSERT_TRUE(pump([&] { return client->count(Type::Disconnected) == 1 && server_.count(Type::Disconnected) == 1; }));
  ASSERT_EQ(3, client->events.size());
  EXPECT_EQ("bye", client->events[1].payload);
  EXPECT_EQ(DisconnectReason::Misbehaving, client->events[2].reason);
}

TEST_P(TransportTest, StaleIdsStopWorking) {
  config_.maxPeers = 1;
  listen();
  auto* first = join();
  const auto stale = server_.peer();
  server_.transport->disconnect(stale, DisconnectReason::Requested);
  EXPECT_TRUE(IsNotFound(server_.transport->send(stale, 0, Delivery::Reliable, asBytes("x"))));
  ASSERT_TRUE(pump([&] { return first->count(Type::Disconnected) == 1 && server_.count(Type::Disconnected) == 1; }));
  EXPECT_TRUE(IsNotFound(first->transport->send(first->peer(), 0, Delivery::Reliable, asBytes("x"))));

  // The new client takes the same slot, and the old id must not reach it.
  auto* second = join();
  const auto current = server_.peer();
  EXPECT_EQ(stale.index, current.index);
  EXPECT_NE(stale.generation, current.generation);
  EXPECT_TRUE(IsNotFound(server_.transport->send(stale, 0, Delivery::Reliable, asBytes("x"))));
  server_.transport->disconnect(stale, DisconnectReason::Requested);
  ASSERT_TRUE(server_.transport->send(current, 0, Delivery::Reliable, asBytes("y")).ok());
  ASSERT_TRUE(pump([&] { return second->count(Type::Message) == 1; }));
  EXPECT_EQ("y", second->messages().front());
  EXPECT_EQ(0, second->count(Type::Disconnected));
}

TEST_P(TransportTest, UnknownIds) {
  listen();
  join();
  for (const auto peer : {PeerId{}, PeerId{.index = 1000, .generation = 1}}) {
    EXPECT_TRUE(IsNotFound(server_.transport->send(peer, 0, Delivery::Reliable, asBytes("x"))));
    EXPECT_EQ(0, server_.transport->stats(peer).bytesSent);
    server_.transport->disconnect(peer, DisconnectReason::Requested);
  }
}

TEST_P(TransportTest, ServerFull) {
  config_.maxPeers = 1;
  listen();
  join();
  auto* rejected = addClient();
  ASSERT_TRUE(pump([&] { return !rejected->events.empty(); }));
  EXPECT_EQ(Type::Disconnected, rejected->events.front().type);
  EXPECT_EQ(DisconnectReason::ServerFull, rejected->events.front().reason);
  EXPECT_EQ(1, server_.events.size());
}

TEST_P(TransportTest, ProtocolMismatch) {
  config_.protocolId = 1;
  listen();
  auto clientConfig = config_;
  clientConfig.protocolId = 2;
  auto* rejected = addClient(clientConfig);
  ASSERT_TRUE(pump([&] { return !rejected->events.empty(); }));
  EXPECT_EQ(Type::Disconnected, rejected->events.front().type);
  EXPECT_EQ(DisconnectReason::ProtocolMismatch, rejected->events.front().reason);
  EXPECT_TRUE(server_.events.empty());
}

TEST_P(TransportTest, DisconnectsFloodingPeer) {
  config_.maxMessagesPerPoll = 4;
  listen();
  auto* client = join();
  for (u32 i = 0; i < 100; ++i) {
    ASSERT_TRUE(client->transport->send(client->peer(), 0, Delivery::Reliable, asBytes("x")).ok());
  }
  client->transport->flush();
  ASSERT_TRUE(pump([&] { return client->count(Type::Disconnected) == 1 && server_.count(Type::Disconnected) == 1; }));
  EXPECT_EQ(DisconnectReason::Misbehaving, server_.last(Type::Disconnected)->reason);
  EXPECT_EQ(DisconnectReason::Misbehaving, client->last(Type::Disconnected)->reason);
  EXPECT_LT(server_.count(Type::Message), 100);
  EXPECT_EQ(Type::Disconnected, server_.events.back().type);
}

TEST_P(TransportTest, CountsBytes) {
  listen();
  auto* client = join();
  const auto sent = client->transport->stats(client->peer()).bytesSent;
  const auto received = server_.transport->stats(server_.peer()).bytesReceived;
  ASSERT_TRUE(client->transport->send(client->peer(), 0, Delivery::Reliable, asBytes("12345")).ok());
  ASSERT_TRUE(pump([&] { return server_.count(Type::Message) == 1; }));
  // Transports may include their own overhead.
  EXPECT_GE(client->transport->stats(client->peer()).bytesSent, sent + 5);
  EXPECT_GE(server_.transport->stats(server_.peer()).bytesReceived, received + 5);
}

TEST_P(TransportTest, DisconnectsSlowPeer) {
  config_.maxQueuedSize = 4000;
  listen();
  auto* client = join();
  const auto peer = server_.peer();
  const std::string payload(1000, 'x');
  // Nothing is polled, so nothing arrives.
  for (u32 i = 0; i < 4; ++i) {
    ASSERT_TRUE(server_.transport->send(peer, 0, Delivery::Reliable, asBytes(payload)).ok());
  }
  EXPECT_EQ(4000, server_.transport->stats(peer).bytesQueued);
  EXPECT_TRUE(IsResourceExhausted(server_.transport->send(peer, 0, Delivery::Reliable, asBytes("x"))));
  EXPECT_TRUE(IsNotFound(server_.transport->send(peer, 0, Delivery::Reliable, asBytes("x"))));

  ASSERT_TRUE(pump([&] { return client->count(Type::Disconnected) == 1 && server_.count(Type::Disconnected) == 1; }));
  EXPECT_EQ(DisconnectReason::TooSlow, server_.last(Type::Disconnected)->reason);
  EXPECT_EQ(DisconnectReason::TooSlow, client->last(Type::Disconnected)->reason);
}

TEST_P(TransportTest, QueueEmptiesOnceDelivered) {
  config_.maxQueuedSize = 4000;
  listen();
  auto* client = join();
  const std::string payload(1000, 'x');
  for (const auto delivery : {Delivery::Reliable, Delivery::Unreliable}) {
    for (u32 i = 0; i < 4; ++i) {
      ASSERT_TRUE(client->transport->send(client->peer(), 0, delivery, asBytes(payload)).ok());
    }
    ASSERT_TRUE(pump([&] { return client->transport->stats(client->peer()).bytesQueued == 0; }));
  }
  EXPECT_EQ(0, client->count(Type::Disconnected));
}

INSTANTIATE_TEST_SUITE_P(Transports, TransportTest,
                         testing::Values(NetworkParam{"Loopback", [] { return std::make_unique<LoopbackNetwork>(); }},
                                         NetworkParam{"Enet", [] { return std::make_unique<EnetNetwork>(); }}),
                         [](const auto& info) { return info.param.name; });

}  // namespace
}  // namespace uinta
