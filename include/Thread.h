// include/Thread.h
#pragma once

#include "NonCopyable.h"
#include <thread>
#include <functional>
#include <memory>
#include <string>
#include <atomic>

class Thread : public NonCopyable {
public:
    using ThreadFunc = std::function<void()>;

    explicit Thread(ThreadFunc func, const std::string& name = std::string());
    ~Thread();

    void start();
    void join();

    bool started() const { return started_; }
    const std::string& name() const { return name_; }

private:
    bool started_;
    bool joined_;
    std::unique_ptr<std::thread> thread_;
    ThreadFunc func_;
    std::string name_;
};