# launcherX

An application launcher as simple as to use **ONLY** on **Windows**.

> [!NOTE]
> This is a learning-based project without AI involved.\
> For a richer experience, though, we recommend checking out [FlowLauncher](https://github.com/Flow-Launcher/Flow.Launcher).

## Prerequisite

- Windows 10 SDK
- MSVC compiler
- CMake
- QT6

## Build

~~~bash
# Release
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release -G Ninja ..
ninja
# Debug
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug -G Ninja ..
ninja
~~~

## Test

~~~bash
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug -DLAUNCHERX_BUILD_TESTS=ON -G Ninja ..
ninja && ctest
~~~

## Thanks

- [spdlog](https://github.com/gabime/spdlog)
- [Catch2](https://github.com/catchorg/Catch2)
