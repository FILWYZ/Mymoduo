// src/Thread.cc
#include "Thread.h"
#include <unistd.h>
#include <sys/syscall.h>

Thread::Thread(ThreadFunc func, const std::string& name)
    : started_(false),
      joined_(false),
      func_(std::move(func)),
      name_(name) {
}

Thread::~Thread() {
    if (started_ && !joined_) {
        thread_->detach(); // 守护线程化
    }
}

void Thread::start() {
    started_ = true;
    // 启动线程
    thread_.reset(new std::thread([this]() {
        // 执行用户传入的函数（在子线程中跑）
        func_();
    }));
}

void Thread::join() {
    joined_ = true;
    if (thread_ && thread_->joinable()) {
        thread_->join();
    }
}