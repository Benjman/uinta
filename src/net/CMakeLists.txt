cmake_minimum_required(VERSION 3.18)
project(net)

set(CMAKE_CXX_STANDARD 20)

list(APPEND NET_SRCS src/byte_stream.cc)
list(APPEND NET_SRCS src/enet_transport.cc)
list(APPEND NET_SRCS src/loopback_transport.cc)

add_library(net STATIC ${NET_SRCS})
add_library(uinta::net ALIAS net)
set_target_properties(net PROPERTIES OUTPUT_NAME uinta_net)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(enet)

# Must not depend on uinta::platform or uinta::engine, which link GLFW and OpenGL.
target_link_libraries(net PUBLIC uinta::core PRIVATE absl::log absl::str_format ${NET_PRIVATE_LIBS})

target_include_directories(
  net
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

find_package(GTest)
if(GTest_FOUND)
  add_subdirectory(test)
endif()
