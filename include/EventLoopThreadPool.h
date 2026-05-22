// include/EventLoopThreadPool.h
#pragma once

#include "NonCopyable.h"
#include <string>
#include <vector>
#include <memory>

class EventLoop;
class EventLoopThread;

class EventLoopThreadPool : public NonCopyable {
public:
    EventLoopThreadPool(EventLoop* baseLoop, const std::string& nameArg = std::string());
    ~EventLoopThreadPool();

    // 设置子线程的数量
    void setThreadNum(int numThreads) { numThreads_ = numThreads; }

    // 启动线程池
    void start();

    // 轮询（Round-Robin）分发：从池子里获取下一个用于处理网络事件的 SubLoop
    EventLoop* getNextLoop();

private:
    EventLoop* baseLoop_; // 主线程的 Loop（MainLoop）
    std::string name_;
    int numThreads_;      // 用户的子线程配置数量
    int next_;            // 轮询计数器

    std::vector<std::unique_ptr<EventLoopThread>> threads_; // 存储所有线程组件
    std::vector<EventLoop*> loops_;                         // 存储所有子线程的 EventLoop 指针
};