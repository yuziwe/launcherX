cmake_minimum_required(VERSION 3.23)

project(launcherX VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_subdirectory(3rd/spdlog)

add_library(sqlite3 STATIC 3rd/sqlite3/sqlite3.c)

set_target_properties(sqlite3
    PROPERTIES
    INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/3rd/sqlite3
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/3rd/sqlite3
)

target_compile_definitions(sqlite3 PRIVATE
    SQLITE_ENABLE_FTS5
    SQLITE_ENABLE_JSON1
    SQLITE_ENABLE_COLUMN_METADATA
)

qt_standard_project_setup()

qt_add_executable(launcherX
    src/search_app.cc
    src/search_app.h
    src/search_service.cc
    src/search_service.h
    src/search_repo.cc
    src/search_repo.h
    src/entry.cc
)

qt_add_resources(launcherX "icons"
    PREFIX "/"
    FILES assets/tray.png
)

target_include_directories(launcherX PRIVATE 3rd/sqlite3)

target_link_libraries(launcherX PRIVATE sqlite3)

target_link_libraries(launcherX PRIVATE Qt6::Core Qt6::Widgets)

target_link_libraries(launcherX PRIVATE spdlog::spdlog $<$<BOOL:${MSVC}>:ws2_32>)

set_target_properties(launcherX PROPERTIES
    WIN32_EXECUTABLE ON
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    message("Enable _LAUNCHERX_DEBUG")
    target_compile_definitions(launcherX PRIVATE _LAUNCHERX_DEBUG)
endif()
