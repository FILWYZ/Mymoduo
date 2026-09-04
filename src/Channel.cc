// Channel.cc
#include "Channel.h"
#include "EventLoop.h"
#include <sys/epoll.h>

// 初始化静态常量（对应 epoll 的基本事件）
const int Channel::kNoneEvent = 0;
// 读事件用边缘触发(ET)：只在"无数据 -> 有数据"翻转时通知一次，要求回调循环读到 EAGAIN，
// 换取更少的重复通知。写事件保持水平触发(LT)：因为写路径靠"写完即摘除写事件"控制，LT 简单无忙轮询。
const int Channel::kReadEvent = EPOLLIN | EPOLLPRI | EPOLLET;
const int Channel::kWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop* loop, int fd)
    : loop_(loop),
      fd_(fd),
      events_(0),
      revents_(0) {
}

Channel::~Channel() {
}

// 核心：当驱动大脑 EventLoop 监测到该 fd 活跃时，就会调用此函数
void Channel::handleEvent() {
    // 1. 如果发生挂起且没有数据可读
    if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN)) {
        if (closeCallback_) closeCallback_();
    }

    // 2. 发生错误
    if (revents_ & EPOLLERR) {
        if (errorCallback_) errorCallback_();
    }

    // 3. 可读事件、紧急数据、对端断开输入
    if (revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP)) {
        if (readCallback_) readCallback_();
    }

    // 4. 可写事件
    if (revents_ & EPOLLOUT) {
        if (writeCallback_) writeCallback_();
    }
}

// 当用户调用 enableReading() 等函数改变事件后，需要通知底层 epoll
void Channel::update() {
    // 这是一个内部契约：Channel 把自己交给所属的 EventLoop，由 Loop 去改动系统 epoll 
    // 我们会在第二阶段实现 EventLoop::updateChannel
    loop_->updateChannel(this);
}

void Channel::remove() {
    // 把自己从所属的 EventLoop 中注销掉
    loop_->removeChannel(this);
}