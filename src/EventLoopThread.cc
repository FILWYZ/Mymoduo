// src/EventLoopThread.cc
#include "EventLoopThread.h"
#include "EventLoop.h"

EventLoopThread::EventLoopThread(const std::string& name)
    : loop_(nullptr),
      thread_(std::bind(&EventLoopThread::threadFunc, this), name) {
}

EventLoopThread::~EventLoopThread() {
    if (loop_ != nullptr) {
        loop_->quit(); // 退出事件循环
        thread_.join(); // 等待子线程彻底退出
    }
}

EventLoop* EventLoopThread::startLoop() {
    thread_.start(); // 启动底层线程，开始走 threadFunc

    EventLoop* loop = nullptr;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        // 关键点：主线程会在这里阻塞，直到子线程在内部把 EventLoop 真正初始化完毕并赋值给 loop_
        while (loop_ == nullptr) {
            cond_.wait(lock);
        }
        loop = loop_;
    }
    return loop;
}

// 该方法在全新的子线程里执行
void EventLoopThread::threadFunc() {
    EventLoop loop; // 独立的线程本地 EventLoop

    {
        std::unique_lock<std::mutex> lock(mutex_);
        loop_ = &loop;
        cond_.notify_one(); // 通知挂起在 startLoop 的主线程，大功告成，可以起来了
    }

    loop.loop(); // 开启子线程的死循环驱动

    // 到了这一步，说明外部调用了 quit，大循环退出了
    std::unique_lock<std::mutex> lock(mutex_);
    loop_ = nullptr;
}