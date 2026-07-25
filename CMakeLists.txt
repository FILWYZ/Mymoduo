cmake_minimum_required(VERSION 3.16)

project(Mymoduo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MYMODUO_BUILD_EXAMPLES "Build example servers" ON)
option(MYMODUO_BUILD_TESTS "Build tests" ON)

add_library(mymoduo_buffer
    src/Buffer.cc
)
target_include_directories(mymoduo_buffer PUBLIC include)
target_compile_options(mymoduo_buffer PRIVATE -Wall -Wextra -Wpedantic)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(mymoduo
        src/Acceptor.cc
        src/Buffer.cc
        src/Channel.cc
        src/EPollPoller.cc
        src/EventLoop.cc
        src/EventLoopThread.cc
        src/EventLoopThreadPool.cc
        src/Logger.cc
        src/Poller.cc
        src/TcpConnection.cc
        src/TcpServer.cc
        src/Thread.cc
    )

    target_include_directories(mymoduo PUBLIC include)
    target_compile_options(mymoduo PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(mymoduo PUBLIC pthread)

    if(MYMODUO_BUILD_EXAMPLES)
        add_executable(mymoduo_echo_server example/main.cc)
        target_link_libraries(mymoduo_echo_server PRIVATE mymoduo)
    endif()
else()
    message(STATUS "Skipping Linux-only Reactor targets on ${CMAKE_SYSTEM_NAME}.")
endif()

if(MYMODUO_BUILD_TESTS)
    enable_testing()

    add_executable(buffer_tests tests/buffer_tests.cc)
    target_link_libraries(buffer_tests PRIVATE mymoduo_buffer)
    add_test(NAME buffer_tests COMMAND buffer_tests)
endif()
