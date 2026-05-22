// EPollPoller.h
#pragma once

#include "Poller.h"
#include <sys/epoll.h>
#include <vector>

class EPollPoller : public Poller {
public:
    EPollPoller(EventLoop* loop);
    ~EPollPoller() override;

    // 覆写基类的方法
    void poll(int timeoutMs, ChannelList* activeChannels) override;
    void updateChannel(Channel* channel) override;
    void removeChannel(Channel* channel) override;

private:
    // 用来初始化 epoll 数组的大小
    static const int kInitEventListSize = 16;

    // 核心私有方法：把 epoll_wait 返回的事件填入 activeChannels 列表
    void fillActiveChannels(int numEvents, ChannelList* activeChannels) const;
    
    // 更新底层 epoll 状态的具体系统调用封装
    void update(int operation, Channel* channel);

    int epollfd_; // 系统的 epoll 句柄
    using EventList = std::vector<struct epoll_event>;
    EventList events_; // 用于盛放 epoll_wait 返回结果的数组（支持动态扩容）
};