cmake_minimum_required(VERSION 3.23)

project(launcherX_utests)

find_package(Catch2 3 QUIET)
if(Catch2_FOUND)
    message(STATUS "Packaged version of Catch will be used.")
else()
    message(STATUS "Bundled version of Catch will be downloaded and used.")
    include(FetchContent)
    FetchContent_Declare(
        Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.15.3
    )
    FetchContent_MakeAvailable(Catch2)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core)
if(Qt6_FOUND)
    message(STATUS "Qt6 package found")
else()
    message(FATAL "Qt6 package missing")
endif()

include_directories(${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/3rd/sqlite3)

enable_testing()

# test_repo
add_executable(test_repo test_repo.cc ${CMAKE_SOURCE_DIR}/src/search_repo.cc)
target_link_libraries(test_repo PRIVATE sqlite3)
target_link_libraries(test_repo PRIVATE spdlog::spdlog $<$<BOOL:${MSVC}>:ws2_32>)
target_link_libraries(test_repo PRIVATE Catch2::Catch2WithMain)
# test_repo

# test_utils
add_executable(test_utils test_utils.cc ${CMAKE_SOURCE_DIR}/src/utils.cc)
target_link_libraries(test_utils PRIVATE Qt6::Core)
target_link_libraries(test_utils PRIVATE spdlog::spdlog $<$<BOOL:${MSVC}>:ws2_32>)
target_link_libraries(test_utils PRIVATE Catch2::Catch2WithMain)
# test_utils

add_test(NAME test_repo  COMMAND test_repo)
add_test(NAME test_utils COMMAND test_utils)
