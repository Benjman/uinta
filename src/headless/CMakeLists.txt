add_executable(headless src/main.cc)
target_link_libraries(headless PRIVATE uinta::engine uinta::platform ${UINTA_LIBS})
target_include_directories(headless PRIVATE ${UINTA_INCLUDES})
