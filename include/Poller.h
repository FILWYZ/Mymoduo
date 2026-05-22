// Poller.h
#pragma once

#include "NonCopyable.h"
#include <vector>
#include <unordered_map>

class Channel;
class EventLoop;

class Poller : public NonCopyable {
public:
    using ChannelList = std::vector<Channel*>;

    Poller(EventLoop* loop);
    virtual ~Poller() = default;

    // 核心接口：必须由子类实现。它负责等待 I/O 事件，并通过 activeChannels 返回活跃的通道
    virtual void poll(int timeoutMs, ChannelList* activeChannels) = 0;

    // 核心接口：更新或移除 Channel 的事件
    virtual void updateChannel(Channel* channel) = 0;
    virtual void removeChannel(Channel* channel) = 0;

    // 判断参数 Channel 是否在当前 Poller 的管辖范围内
    bool hasChannel(Channel* channel) const;

protected:
    // key: fd, value: Channel*
    using ChannelMap = std::unordered_map<int, Channel*>;
    ChannelMap channels_;

private:
    EventLoop* ownerLoop_; // 所属的事件循环
};