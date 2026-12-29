list(APPEND NET_TEST_SRCS src/byte_stream_test.cc)
list(APPEND NET_TEST_SRCS src/enet_transport_test.cc)
list(APPEND NET_TEST_SRCS src/loopback_transport_test.cc)
list(APPEND NET_TEST_SRCS src/transport_test.cc)

add_executable(net_test ${NET_TEST_SRCS})
target_link_libraries(net_test uinta::net GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(net_test PROPERTIES TIMEOUT 2)
