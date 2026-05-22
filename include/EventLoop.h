// include/EventLoop.h
#pragma once

#include "NonCopyable.h"
#include <vector>
#include <atomic>
#include <memory>
#include <mutex>
#include <functional>
#include <thread>

class Channel;
class Poller;

class EventLoop : public NonCopyable {
public:
    using ChannelList = std::vector<Channel*>;
    using Functor = std::function<void()>;

    EventLoop();
    ~EventLoop();

    void loop();
    void quit();

    // 在当前 loop 线程中立刻执行回调；如果不在当前线程，则塞入任务队列并唤醒该 loop 线程
    void runInLoop(Functor cb);
    // 把回调放入队列，等待 loop 线程被唤醒后执行
    void queueInLoop(Functor cb);

    // 用来唤醒当前 loop 线程的函数
    void wakeup();

    void updateChannel(Channel* channel);
    void removeChannel(Channel* channel);
    bool hasChannel(Channel* channel);

    // 判断当前线程是否就是创建这个 EventLoop 的线程
    bool isInLoopThread() const { return threadId_ == std::this_thread::get_id(); }

private:
    void handleRead();        // 处理 wakeupfd 的读事件
    void doPendingFunctors(); // 执行任务队列中的回调

    std::atomic<bool> looping_;
    std::atomic<bool> quit_;
    const std::thread::id threadId_; // 记录当前 loop 所属的线程 ID

    std::unique_ptr<Poller> poller_;
    ChannelList activeChannels_;

    // 跨线程唤醒的核心组件
    int wakeupFd_; 
    std::unique_ptr<Channel> wakeupChannel_;

    // 跨线程任务队列
    std::mutex mutex_;
    std::vector<Functor> pendingFunctors_; // 存储其他线程分发给当前 loop 的任务
    std::atomic<bool> callingPendingFunctors_; // 标记当前是否正在执行任务队列
};