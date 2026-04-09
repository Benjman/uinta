# Uinta Engine

Another C++ game engine.

## What Exists

- Modular CMake build system with three components
- Fundamental type definitions (integer/float aliases)
- `Engine` class with game loop, tick/render stages, and event system
- `AppConfig` system for YAML-based configuration with typed getters/setters
- Platform layer with windowing, input polling, and monitor support (GLFW backend)
- Typed command-line arguments that programs can extend with their own (`ArgsProcessor`)
- File I/O utilities with search path resolution and RAII reader (`File`)
- OpenGL API abstraction with mock support for testing
- OpenGL rendering primitives: `Shader`, `Vbo`, `Vao`, `Uniform`, and `Texture` classes
- `Mesh` class with vertex/element storage, primitive generation (Cube, Plane), and transform utilities
- OpenGL state guards: `CapabilityGuard`, `DepthTestGuard`, `CullFaceGuard`, `PolygonMode`
- `Scene` system with layered scene management, lifecycle events, and debug UI
- `LocalizationSystem` service with per-locale YAML text, named placeholders checked at compile time (`Message`), and extra text from games and plugins (`addSource()`)
- Code style enforcement (Google C++ style via clang-format, cpplint)
- Debug/Release build configuration
- Headless mode for running `Engine` as a server, with no window, display, or GPU (`HeadlessPlatform`, `NullOpenGLApi`)
- Optional fixed timestep with render interpolation (`EngineState::tickInterval`)

## Architecture

| Module   | Purpose                           |
|----------|-----------------------------------|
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
- [Dear ImGui](https://github.com/ocornut/imgui)
- [glm](https://github.com/g-truc/glm)
- OpenGL headers
- [stb](https://github.com/nothings/stb)
- [yaml-cpp](https://github.com/jbeder/yaml-cpp)
