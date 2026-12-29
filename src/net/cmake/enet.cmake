# Compiles ENet as our own target. Its CMake file has no package export and installs to lib/static.
set(ENET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/enet" CACHE PATH "ENet source directory")

if(NOT EXISTS "${ENET_DIR}/include/enet/enet.h")
  message(FATAL_ERROR
    "enet submodule not found at ${ENET_DIR}. "
    "Initialize git submodules with: git submodule update --init --recursive")
endif()

add_library(enet STATIC
  ${ENET_DIR}/callbacks.c
  ${ENET_DIR}/compress.c
  ${ENET_DIR}/host.c
  ${ENET_DIR}/list.c
  ${ENET_DIR}/packet.c
  ${ENET_DIR}/peer.c
  ${ENET_DIR}/protocol.c
  ${ENET_DIR}/unix.c
  ${ENET_DIR}/win32.c)

# Avoids clashing with a system-wide libenet.
set_target_properties(enet PROPERTIES OUTPUT_NAME uinta_enet)

# Private to uinta::net, so its headers aren't installed.
target_include_directories(enet SYSTEM PUBLIC $<BUILD_INTERFACE:${ENET_DIR}/include>)

if(WIN32)
  target_link_libraries(enet PRIVATE winmm ws2_32)
else()
  # The same checks as ENet's own CMake file.
  include(CheckFunctionExists)
  include(CheckStructHasMember)
  include(CheckTypeSize)
  foreach(function fcntl poll getaddrinfo getnameinfo gethostbyname_r gethostbyaddr_r inet_pton inet_ntop)
    string(TOUPPER "HAS_${function}" definition)
    check_function_exists(${function} ENET_${definition})
    if(ENET_${definition})
      target_compile_definitions(enet PRIVATE ${definition}=1)
    endif()
  endforeach()

  check_struct_has_member("struct msghdr" msg_flags "sys/types.h;sys/socket.h" ENET_HAS_MSGHDR_FLAGS)
  if(ENET_HAS_MSGHDR_FLAGS)
    target_compile_definitions(enet PRIVATE HAS_MSGHDR_FLAGS=1)
  endif()

  set(CMAKE_EXTRA_INCLUDE_FILES sys/types.h sys/socket.h)
  check_type_size(socklen_t ENET_SOCKLEN_T BUILTIN_TYPES_ONLY)
  unset(CMAKE_EXTRA_INCLUDE_FILES)
  if(HAVE_ENET_SOCKLEN_T)
    target_compile_definitions(enet PRIVATE HAS_SOCKLEN_T=1)
  endif()
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  # ENet shifts into the sign bit when it handles fragments, which UndefinedBehaviorSanitizer reports.
  target_compile_options(enet PRIVATE -fno-sanitize=shift-base)
endif()

list(APPEND NET_PRIVATE_LIBS enet)
