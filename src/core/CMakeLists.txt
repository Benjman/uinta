cmake_minimum_required(VERSION 3.18)
project(core)

add_library(core INTERFACE)
add_library(uinta::core ALIAS core)

target_compile_features(core INTERFACE cxx_std_20)

target_include_directories(
  core
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

target_link_libraries(core INTERFACE absl::status absl::statusor)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
