// include/EventLoopThread.h
#pragma once

#include "NonCopyable.h"
#include "Thread.h"
#include <mutex>
#include <condition_variable>

class EventLoop;

class EventLoopThread : public NonCopyable {
public:
    EventLoopThread(const std::string& name = std::string());
    ~EventLoopThread();

    // 开启线程，并返回该线程中创建的 EventLoop 指针
    EventLoop* startLoop();

private:
    void threadFunc(); // 子线程实际运行的函数

    EventLoop* loop_;
    Thread thread_;
    std::mutex mutex_;
    std::condition_variable cond_;
};