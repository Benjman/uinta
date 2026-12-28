#include "uinta/net/loopback_transport.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>

#include "uinta/types.h"

// Behavior specific to loopback. `transport_test.cc` covers what every transport shares.

namespace uinta {

constexpr std::array<u8, 3> Payload = {1, 2, 3};

TEST(LoopbackTransport, ConnectsInOnePoll) {
  auto server = LoopbackTransport::listen();
  auto client = LoopbackTransport::connect(server.get());
  ASSERT_EQ(1, server->poll(0).size());
  ASSERT_EQ(1, client->poll(0).size());
  EXPECT_TRUE(server->poll(0).empty());
  EXPECT_TRUE(client->poll(0).empty());
}

TEST(LoopbackTransport, SendingDoesNotChangeLastPoll) {
  auto server = LoopbackTransport::listen();
  auto client = LoopbackTransport::connect(server.get());
  const auto serverPeer = client->poll(0).front().peer;
  server->poll(0);

  ASSERT_TRUE(client->send(serverPeer, 0, Delivery::Reliable, Payload).ok());
  const auto events = server->poll(0);
  ASSERT_EQ(1, events.size());

  // Sent while the receiver is still handling its events, so it must wait for the next poll.
  ASSERT_TRUE(client->send(serverPeer, 0, Delivery::Reliable, Payload).ok());
  ASSERT_EQ(1, events.size());
  EXPECT_TRUE(std::ranges::equal(Payload, events.front().payload));
  EXPECT_EQ(1, server->poll(0).size());
}

TEST(LoopbackTransport, DestroyedClientTimesOut) {
  auto server = LoopbackTransport::listen();
  auto client = LoopbackTransport::connect(server.get());
  const auto peer = server->poll(0).front().peer;
  client.reset();
  // The server hasn't noticed yet, so the message is lost rather than refused.
  EXPECT_TRUE(server->send(peer, 0, Delivery::Reliable, Payload).ok());
  const auto events = server->poll(0);
  ASSERT_EQ(1, events.size());
  EXPECT_EQ(NetEvent::Type::Disconnected, events.front().type);
  EXPECT_EQ(DisconnectReason::TimedOut, events.front().reason);
}

TEST(LoopbackTransport, DestroyedServerTimesOut) {
  auto server = LoopbackTransport::listen();
  auto client = LoopbackTransport::connect(server.get());
  client->poll(0);
  server.reset();
  const auto events = client->poll(0);
  ASSERT_EQ(1, events.size());
  EXPECT_EQ(DisconnectReason::TimedOut, events.front().reason);
}

TEST(LoopbackTransport, BothSidesDisconnectAtOnce) {
  auto server = LoopbackTransport::listen();
  auto client = LoopbackTransport::connect(server.get());
  const auto clientPeer = server->poll(0).front().peer;
  const auto serverPeer = client->poll(0).front().peer;
  server->disconnect(clientPeer, DisconnectReason::Requested);
  client->disconnect(serverPeer, DisconnectReason::Requested);
  EXPECT_EQ(1, server->poll(0).size());
  EXPECT_EQ(1, client->poll(0).size());
  EXPECT_TRUE(server->poll(0).empty());
  EXPECT_TRUE(client->poll(0).empty());
}

}  // namespace uinta
