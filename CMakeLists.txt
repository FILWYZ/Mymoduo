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
        src/MemoryPool.cc
        src/Poller.cc
        src/RpcClient.cc
        src/RpcCodec.cc
        src/RpcServer.cc
        src/TcpConnection.cc
        src/TcpServer.cc
        src/Thread.cc
        src/TimerQueue.cc
    )

    target_include_directories(mymoduo PUBLIC include)
    target_compile_options(mymoduo PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(mymoduo PUBLIC pthread)

    if(MYMODUO_BUILD_EXAMPLES)
        add_executable(mymoduo_rpc_server example/main.cc)
        target_link_libraries(mymoduo_rpc_server PRIVATE mymoduo)

        add_executable(mymoduo_rpc_client example/rpc_client.cc)
        target_link_libraries(mymoduo_rpc_client PRIVATE mymoduo)
    endif()

    if(MYMODUO_BUILD_TESTS)
        add_executable(timer_queue_test tests/timer_queue_test.cc)
        target_link_libraries(timer_queue_test PRIVATE mymoduo)
        add_test(NAME timer_queue_test COMMAND timer_queue_test)

        add_executable(threadpool_test tests/threadpool_test.cc)
        target_link_libraries(threadpool_test PRIVATE mymoduo)
        add_test(NAME threadpool_test COMMAND threadpool_test)

        add_executable(memory_pool_test tests/memory_pool_test.cc)
        target_link_libraries(memory_pool_test PRIVATE mymoduo)
        add_test(NAME memory_pool_test COMMAND memory_pool_test)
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
