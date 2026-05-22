// Channel.h
#pragma once

#include "NonCopyable.h"
#include <functional>
#include <memory>

// 前置声明，避免头文件循环引用
class EventLoop;

class Channel : public NonCopyable {
public:
    using EventCallback = std::function<void()>;

    Channel(EventLoop* loop, int fd);
    ~Channel();

    // 当 fd 收到 epoll 的事件通知后，EventLoop 会调用这个函数来执行对应的回调
    void handleEvent();

    // 设置各类事件的回调函数
    void setReadCallback(EventCallback cb) { readCallback_ = std::move(cb); }
    void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
    void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
    void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }

    int fd() const { return fd_; }
    int events() const { return events_; }
    void set_revents(int revt) { revents_ = revt; } // epoll 返回的实际事件

    // 判断当前 fd 是否关注了某些事件
    bool isNoneEvent() const { return events_ == kNoneEvent; }
    bool isWriting() const { return events_ & kWriteEvent; }
    bool isReading() const { return events_ & kReadEvent; }

    // 核心操作：改变 fd 关心的事件，并同步到 epoll 中
    void enableReading() { events_ |= kReadEvent; update(); }
    void disableReading() { events_ &= ~kReadEvent; update(); }
    void enableWriting() { events_ |= kWriteEvent; update(); }
    void disableWriting() { events_ &= ~kWriteEvent; update(); }
    void disableAll() { events_ = kNoneEvent; update(); }

    // 从 EventLoop 中移除自己
    void remove();

private:
    void update(); // 调用 loop_->updateChannel(this)

    // 三种事件状态的常量定义
    static const int kNoneEvent;
    static const int kReadEvent;
    static const int kWriteEvent;

    EventLoop* loop_; // 这个 Channel 属于哪一个 EventLoop
    const int fd_;    // 它负责监控的 fd
    int events_;      // 它注册关心的事件（比如 EPOLLIN | EPOLLOUT）
    int revents_;     // epoll 实际返回给它的事件类型

    // 针对不同事件的回调函数
    EventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback closeCallback_;
    EventCallback errorCallback_;
};