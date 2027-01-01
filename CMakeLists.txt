cmake_minimum_required(VERSION 3.20)

project(
    NanoBook
    VERSION 0.1.0
    LANGUAGES CXX
)

option(NANOBOOK_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(nanobook_project_options INTERFACE)
target_compile_features(nanobook_project_options INTERFACE cxx_std_20)

if(MSVC)
    target_compile_options(nanobook_project_options INTERFACE /W4 /permissive-)
else()
    target_compile_options(
        nanobook_project_options
        INTERFACE
            -Wall
            -Wextra
            -Wpedantic
    )
endif()

if(NANOBOOK_ENABLE_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang|GNU")
        target_compile_options(
            nanobook_project_options
            INTERFACE
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
        )
        target_link_options(
            nanobook_project_options
            INTERFACE
                -fsanitize=address,undefined
        )
    else()
        message(FATAL_ERROR "Sanitizers are not configured for this compiler")
    endif()
endif()

add_library(
    nanobook_reference
    STATIC
        src/reference_order_book.cpp
        src/replay.cpp
        src/command_codec.cpp
        src/command_file.cpp
)

target_include_directories(
    nanobook_reference
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(
    nanobook_reference
    PUBLIC
        nanobook_project_options
)

add_executable(nanobook examples/basic_matching.cpp)
target_link_libraries(nanobook PRIVATE nanobook_reference)

add_executable(nanobook_replay tools/nanobook_replay.cpp)
target_link_libraries(nanobook_replay PRIVATE nanobook_reference)

add_subdirectory(benchmarks)

include(CTest)

if(BUILD_TESTING)
    add_executable(
        reference_order_book_tests
        tests/reference_order_book_tests.cpp
    )
    target_link_libraries(
        reference_order_book_tests
        PRIVATE
            nanobook_reference
    )
    add_test(
        NAME reference_order_book_tests
        COMMAND reference_order_book_tests
    )

    add_executable(
        replay_tests
        tests/replay_tests.cpp
    )
    target_link_libraries(
        replay_tests
        PRIVATE
            nanobook_reference
    )
    add_test(
        NAME replay_tests
        COMMAND replay_tests
    )
endif()
