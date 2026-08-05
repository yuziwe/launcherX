# launcherX

An application launcher as simple as to use ONLY on Windows.

## Prerequisite

- Windows 10 SDK
- MSVC compiler
- CMake
- QT6

## Build

~~~bash
mkdir -p build && cd build
cmake -G Ninja ..
ninja
~~~

## Test

~~~bash
mkdir -p build && cd build
cmake -G Ninja -DLAUNCHERX_BUILD_TESTS=ON ..
ninja && ctest
~~~

## Thanks

- [spdlog](https://github.com/gabime/spdlog)
- [Catch2](https://github.com/catchorg/Catch2)
