cmake_minimum_required(VERSION 3.23)

project(launcherX VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(LAUNCHERX_BUILD_TESTS "Build tests" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_subdirectory(3rd)

if(LAUNCHERX_BUILD_TESTS)
    message(STATUS "Generating tests")
    enable_testing()
    add_subdirectory(tests)
endif(LAUNCHERX_BUILD_TESTS)

qt_standard_project_setup()

include_directories(src/include 3rd/sqlite3)

qt_add_executable(launcherX
    src/search_app.cc
    src/include/search_app.h
    src/search_service.cc
    src/include/search_service.h
    src/search_repo.cc
    src/include/search_repo.h
    src/timer.cc
    src/include/timer.h
    src/utils.cc
    src/include/utils.h
    src/entry.cc
)

qt_add_resources(launcherX "icons"
    PREFIX "/"
    FILES assets/tray.png
)

target_link_libraries(launcherX PRIVATE sqlite3)

target_link_libraries(launcherX PRIVATE Qt6::Core Qt6::Widgets)

target_link_libraries(launcherX PRIVATE spdlog::spdlog $<$<BOOL:${MSVC}>:ws2_32>)

set_target_properties(launcherX PROPERTIES
    WIN32_EXECUTABLE ON
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(STATUS "Enable _LAUNCHERX_DEBUG")
    target_compile_definitions(launcherX PRIVATE _LAUNCHERX_DEBUG)
endif()
