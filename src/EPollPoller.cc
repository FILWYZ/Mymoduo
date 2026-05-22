// EPollPoller.cc
#include "EPollPoller.h"
#include "Channel.h"
#include <unistd.h>
#include <cstring>
#include <iostream>

// 区分 Channel 的状态
const int kNew = -1;
const int kAdded = 1;
const int kDeleted = 2;

EPollPoller::EPollPoller(EventLoop* loop)
    : Poller(loop),
      epollfd_(::epoll_create1(EPOLL_CLOEXEC)), // 经典带上 CLOEXEC 标志
      events_(kInitEventListSize) {
    if (epollfd_ < 0) {
        std::cerr << "epoll_create1 error" << std::endl;
    }
}

EPollPoller::~EPollPoller() {
    ::close(epollfd_);
}

void EPollPoller::poll(int timeoutMs, ChannelList* activeChannels) {
    // 核心：调用系统的 epoll_wait
    int numEvents = ::epoll_wait(epollfd_, &*events_.begin(), static_cast<int>(events_.size()), timeoutMs);
    
    if (numEvents > 0) {
        fillActiveChannels(numEvents, activeChannels);
        // 如果把 events 数组塞满了，说明并发量上来了，我们需要给向量动态扩容
        if (numEvents == static_cast<int>(events_.size())) {
            events_.resize(events_.size() * 2);
        }
    } else if (numEvents == 0) {
        // timeout 满，什么都没发生
    } else {
        std::cerr << "epoll_wait error" << std::endl;
    }
}

// 核心：把发生的底层事件还原成对应的 Channel，推入活跃列表
void EPollPoller::fillActiveChannels(int numEvents, ChannelList* activeChannels) const {
    for (int i = 0; i < numEvents; ++i) {
        // 当初 epoll_ctl 绑定的 ptr 就是 Channel 指针
        Channel* channel = static_cast<Channel*>(events_[i].data.ptr);
        channel->set_revents(events_[i].events);
        activeChannels->push_back(channel); // 丢给 EventLoop 去统一调度执行
    }
}

// 当 Channel 调用 enableReading() 时，最终会调用此函数修改 epoll 状态
void EPollPoller::updateChannel(Channel* channel) {
    // 假设我们在设计中，给 Channel 的指针用特定的方式标记，或者在这里直接用 map 判断
    int fd = channel->fd();
    
    // 这里做个简化版的状态判断逻辑：通过是否存在于 channels_ 映射表来区分
    if (channels_.find(fd) == channels_.end()) {
        // 说明是个全新的 Channel
        channels_[fd] = channel;
        update(EPOLL_CTL_ADD, channel);
    } else {
        // 已经在关注列表中
        if (channel->isNoneEvent()) {
            update(EPOLL_CTL_DEL, channel); // 都不关心了，就从 epoll 删掉
        } else {
            update(EPOLL_CTL_MOD, channel); // 还有关心的，修改下事件
        }
    }
}

void EPollPoller::removeChannel(Channel* channel) {
    int fd = channel->fd();
    channels_.erase(fd);
    if (!channel->isNoneEvent()) {
        update(EPOLL_CTL_DEL, channel);
    }
}

void EPollPoller::update(int operation, Channel* channel) {
    struct epoll_event event;
    ::memset(&event, 0, sizeof(event));
    event.events = channel->events();
    event.data.ptr = channel; // 关键纽带：把 Channel 指针当参数绑到 epoll 事件里
    int fd = channel->fd();

    if (::epoll_ctl(epollfd_, operation, fd, &event) < 0) {
        std::cerr << "epoll_ctl error, op=" << operation << " fd=" << fd << std::endl;
    }
}