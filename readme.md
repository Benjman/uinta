# Uinta Engine

Another C++ game engine.

## What Exists

- Modular CMake build system with separately linkable modules
- Fundamental type definitions (integer/float aliases)
- `Engine` class with game loop, tick/render stages, and event system
- `AppConfig` system for YAML-based configuration with typed getters/setters
- Platform layer with windowing, input polling, and monitor support (GLFW backend)
- Typed command-line arguments that programs can extend with their own (`ArgsProcessor`)
- File I/O utilities with search path resolution and RAII reader (`File`)
- OpenGL API abstraction with mock support for testing
- OpenGL rendering primitives: `Shader`, `Vbo`, `Vao`, `Uniform`, and `Texture` classes
- `BasicShader` with lighting, MVP matrices, and debug visualization modes (sway, UV, normals)
- `Mesh` class with vertex/element storage, primitive generation (Cube, Plane), and transform utilities
- OpenGL state guards: `CapabilityGuard`, `DepthTestGuard`, `CullFaceGuard`, `PolygonMode`
- `Scene` system with layered scene management, lifecycle events, and debug UI
- `Input` system with key/mouse/scroll handling, event subscriptions, and input tokens
- `Camera` system with configurable camera, serialization, event handling, and debug UI
- Text rendering that stays sharp at any size, in the UI or in the world (`Font`, `LayoutText`, `TextRenderer`)
- Code style enforcement (Google C++ style via clang-format, cpplint)
- Debug/Release build configuration
- Headless mode for running `Engine` as a server, with no window, display, or GPU (`HeadlessPlatform`, `NullOpenGLApi`)
- Optional fixed timestep with render interpolation (`EngineState::tickInterval`)
- Networking: `ByteWriter` and `ByteReader` for messages, and a `Transport` interface that works over UDP (`EnetTransport`) or within one process (`LoopbackTransport`)

## Architecture

| Module   | Purpose                           |
|----------|-----------------------------------|
| core     | Basic types and error handling    |
| net      | Messages between server and clients |
| platform | OS/windowing abstraction (GLFW)   |
| engine   | Core engine functionality         |

The demo application (`app`) lives in the sibling `uinta-game` project, which consumes this repo as an installed `find_package(uinta)` package rather than building in-tree.

## Command-line arguments

Every program accepts the arguments in `uinta::args`. Declare your own with `uinta::CliArg<T>`, where `T` is `bool`, `i32`,
`f32`, or `std::string`, and pass them to `ArgsProcessor`:

```cpp
constexpr uinta::CliArg<bool> Bot{.name = "bot", .help = "Play against a bot"};

uinta::ArgsProcessor args(argc, argv, {Bot});
const bool hasBot = args.get(Bot).value_or(false);
```

Values are given as `--name=value`, and a `bool` can be just `--name`. `--help` lists every argument. Unknown, repeated, and
invalid arguments are errors that exit the program.

## Headless mode

A headless program is a desktop `main()` with the platform and OpenGL API swapped:

```cpp
uinta::HeadlessPlatform platform;
uinta::ViewportManager viewport;
uinta::Engine engine({
    .platform = &platform,
    .gl = uinta::NullOpenGLApi::Instance(),
    .appConfig = &appConfig,
    .args = &args,
    .viewport = &viewport,
});
engine.state().tickInterval(1.0 / 20);
engine.addScene<ServerScene>();
engine.run();
```

`src/headless` is a complete example, including `SIGINT` and `SIGTERM` handling. It runs until it gets one of them:

```sh
./build/src/headless/headless
```

Always set `tickInterval`. Without it, ticks run back to back and use a full CPU core.

Rules for headless programs:

- **Pass the engine's OpenGL API to every GL object.** Get it with `engine()->service<const OpenGLApi>()`.
- **Don't add debug UI scenes.** They call ImGui's GLFW and OpenGL backends directly, bypassing `OpenGLApi`.
- **Simulate in tick hooks.** `preRender`, `render`, `renderUi`, `renderDebug`, and `postRender` never run.
- **Don't use the window.** `Platform::window()` is null.
- **Don't flush the shared config.** By default, every program uses the same `uinta/config.yml`, and `CameraManager`
  writes its settings to it on destruction. Give the server its own file by passing a path to `AppConfigYamlImpl`,
  or skip `appConfig.flush()`.
- **Shader files must exist.** `NullOpenGLApi` skips compilation, but a missing shader file is still fatal.

GLFW and OpenGL are still link dependencies, so their shared libraries must be installed on the server.

### Fixed timestep

`tickInterval` also works in desktop programs. Every tick hook then receives exactly that interval, and
`EngineState::tickAlpha()` tells render hooks how far the frame is between two ticks. After a stall, the engine catches
up on at most `maxFrameTime` seconds (0.25 by default, and never less than two ticks) and logs a warning about the rest.

Input is polled once per frame, but a frame can contain zero ticks or several. A key press can therefore be missed or
seen twice if it's read in `tick()`. Read input in `preRender()` and queue it for the next tick.

## Networking

`uinta::net` moves messages between a server and its clients, and the game decides what they mean. It doesn't depend on
`platform` or `engine`.

```cpp
// Over UDP. Both return a `StatusOr`.
auto server = uinta::EnetTransport::listen(port, config);
auto client = uinta::EnetTransport::connect("127.0.0.1", port, config);

// Within one process, for single-player and tests.
auto server = uinta::LoopbackTransport::listen(config);
auto client = uinta::LoopbackTransport::connect(server.get(), config);
```

After that, they're all used the same way:

```cpp
for (const auto& event : server->poll(now)) {
  if (event.type != uinta::NetEvent::Type::Message) continue;
  uinta::ByteReader reader(event.payload);
  const auto type = reader.read<uinta::u8>();
  const auto name = reader.readString(32);
  if (!reader.isComplete()) {
    server->disconnect(event.peer, uinta::DisconnectReason::Misbehaving);
  }
}
```

- **Poll in `preTick()`, and send and `flush()` in `postTick()`.**
- **Peer ids come from `Connected` events.** Every one is followed by exactly one `Disconnected`.
- **Event payloads only last until the next `poll()`.** Copy anything that you need for longer.
- **Validate what you read.** `ByteReader` checks the encoding, not the values.
- **Set `TransportConfig::protocolId`** to a number of your own, so that other programs are turned away.
- **To shut down, disconnect every peer and `flush()`** before destroying the transport. Otherwise, the other side waits
  for a timeout.
- **Don't expose a server to the internet.** Traffic is neither encrypted nor authenticated. Servers only accept
  connections from the same machine unless `listen()` is given another address, such as `0.0.0.0` for a local network.

## Building

> **Note:** This has only been tested on Arch Linux with the Wayland compositer. No guarantees for anything.

```sh
git clone --recurse-submodules --shallow-submodules git@github.com:Benjman/uinta.git
cmake -B build . -DCMAKE_INSTALL_PREFIX=<prefix> && make -j$(nproc) --directory build
cmake --install build
```

To run the demo, build the `uinta-game` project against the installed
package: `cmake -B build . -DCMAKE_PREFIX_PATH=<prefix>` from within
`uinta-game`, then build and run its `app` target.

### Required libraries

The following libraries are required to be available on your path prior to building:

- [Abseil](https://github.com/abseil/abseil-cpp)
- [assimp](https://github.com/assimp/assimp)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [glm](https://github.com/g-truc/glm)
- [Manifold](https://github.com/elalish/manifold)
- OpenGL headers
- [stb](https://github.com/nothings/stb)
- [yaml-cpp](https://github.com/jbeder/yaml-cpp)
