list(APPEND ENGINE_TEST_SRCS src/app_config_yaml_test.cc)
list(APPEND ENGINE_TEST_SRCS src/defs_test.cc)
list(APPEND ENGINE_TEST_SRCS src/direction_test.cc)
list(APPEND ENGINE_TEST_SRCS src/easing_test.cc)
list(APPEND ENGINE_TEST_SRCS src/engine_fixed_timestep_test.cc)
list(APPEND ENGINE_TEST_SRCS src/engine_test.cc)
list(APPEND ENGINE_TEST_SRCS src/gl/capability_guard_test.cc)
list(APPEND ENGINE_TEST_SRCS src/gl/depth_test_guard_test.cc)
list(APPEND ENGINE_TEST_SRCS src/headless_engine_test.cc)
list(APPEND ENGINE_TEST_SRCS src/locale_test.cc)
list(APPEND ENGINE_TEST_SRCS src/localization_system_test.cc)
list(APPEND ENGINE_TEST_SRCS src/message_test.cc)
list(APPEND ENGINE_TEST_SRCS src/null_gl_objects_test.cc)
list(APPEND ENGINE_TEST_SRCS src/ring_buffer_test.cc)
list(APPEND ENGINE_TEST_SRCS src/running_average_test.cc)
list(APPEND ENGINE_TEST_SRCS src/scene_system_test.cc)
list(APPEND ENGINE_TEST_SRCS src/scene_test.cc)
list(APPEND ENGINE_TEST_SRCS src/service_registry_test.cc)
list(APPEND ENGINE_TEST_SRCS src/shader_test.cc)
list(APPEND ENGINE_TEST_SRCS src/smooth_float_test.cc)
list(APPEND ENGINE_TEST_SRCS src/smooth_vec_test.cc)
list(APPEND ENGINE_TEST_SRCS src/spatial_test.cc)
list(APPEND ENGINE_TEST_SRCS src/text_pattern_test.cc)
list(APPEND ENGINE_TEST_SRCS src/texture_test.cc)
list(APPEND ENGINE_TEST_SRCS src/uniform_test.cc)
list(APPEND ENGINE_TEST_SRCS src/vao_test.cc)
list(APPEND ENGINE_TEST_SRCS src/vbo_test.cc)

add_executable(engine_test ${ENGINE_TEST_SRCS})
target_link_libraries(engine_test
  ${UINTA_LIBS}
  uinta::engine
  uinta::platform
  GTest::gtest_main)
target_include_directories(engine_test PRIVATE include ${UINTA_INCLUDES}
  ${UINTA_TEST_INCLUDES})

include(GoogleTest)
gtest_discover_tests(engine_test PROPERTIES TIMEOUT 2)
