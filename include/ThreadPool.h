// include/ThreadPool.h
#pragma once

#include "NonCopyable.h"
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// 基于 std::packaged_task + std::future 的异步任务线程池
// 设计目标：把耗 CPU 的任务从 IO 线程里剥离出去，调用方拿到 future 异步取结果。
// 关键点：
//   1. packaged_task 把"要执行的函数"和"结果的 future"绑在一起，且能把任务里抛出的异常
//      存进 future，由 future.get() 重新抛出——这是裸 std::function 做不到的。
//   2. packaged_task 只能移动不能拷贝，用 shared_ptr 包一层，让入队的 lambda 可拷贝。
class ThreadPool : public NonCopyable {
public:
    explicit ThreadPool(size_t numThreads) : stop_(false) {
        for (size_t i = 0; i < numThreads; ++i) {
            workers_.emplace_back(std::thread(&ThreadPool::workerLoop, this));
        }
    }

    ~ThreadPool() {
        stop();
    }

    // 提交任务并返回 future；任务抛出的异常会通过 future.get() 重新抛出
    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<typename std::result_of<F(Args...)>::type> {
        using return_type = typename std::result_of<F(Args...)>::type;

        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...));
        std::future<return_type> result = task->get_future();

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) {
                throw std::runtime_error("ThreadPool::submit on stopped pool");
            }
            tasks_.emplace([task]() { (*task)(); });
        }
        cond_.notify_one();
        return result;
    }

    // 优雅停止：置停止标志、唤醒所有工作线程并 join（幂等）
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) {
                return;
            }
            stop_ = true;
        }
        cond_.notify_all();
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

private:
    void workerLoop() {
        for (;;) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                // 用条件循环避免虚假唤醒（spurious wakeup）
                cond_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
                if (stop_ && tasks_.empty()) {
                    return;
                }
                task = std::move(tasks_.front());
                tasks_.pop();
            }
            task(); // 锁外执行，避免慢任务阻塞其他线程 submit
        }
    }

    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mutex_;
    std::condition_variable cond_;
    bool stop_;
};
