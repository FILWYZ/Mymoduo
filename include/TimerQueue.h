// include/TimerQueue.h
#pragma once

#include "NonCopyable.h"
#include "Channel.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>

class EventLoop;

// 基于 timerfd + std::set 的定时器队列
// 设计目标：把"定时"统一成"可等待的 fd 事件"，让定时器与 IO 事件在同一个 epoll 循环里分发，
//           避免为定时器单开线程。到点后 timerfd 可读，读出的计数值是"自上次以来到期的次数"。
class TimerQueue : public NonCopyable {
public:
    using TimerCallback = std::function<void()>;
    using TimePoint = std::chrono::steady_clock::time_point;

    explicit TimerQueue(EventLoop* loop);
    ~TimerQueue();

    // 注册一个定时器，返回定时器 id（可用于 cancel）
    // when     绝对到期时间（steady_clock，单调时钟）
    // interval 重复间隔（秒），>0 表示周期性定时器，0 表示一次性
    int64_t addTimer(TimerCallback cb, TimePoint when, double interval);

    // 取消定时器（幂等；取消一个已到期/不存在的定时器无副作用）
    void cancel(int64_t timerId);

private:
    // 单个定时器：持有回调、到期时间、重复间隔与唯一序号
    struct Timer {
        TimerCallback callback;
        TimePoint expiration;
        double interval; // 秒
        int64_t sequence;

        Timer(TimerCallback cb, TimePoint when, double iv, int64_t seq)
            : callback(std::move(cb)), expiration(when), interval(iv), sequence(seq) {}

        bool repeat() const { return interval > 0.0; }

        // 周期性定时器：把到期时间往后推一个 interval
        void restart(TimePoint now) {
            expiration = now + std::chrono::duration_cast<TimePoint::duration>(
                                   std::chrono::duration<double>(interval));
        }
    };

    // std::set 的排序准则：先按到期时间，再按序号（保证同一时刻的定时器也有稳定序）
    struct TimerCompare {
        bool operator()(const std::shared_ptr<Timer>& lhs,
                        const std::shared_ptr<Timer>& rhs) const {
            if (lhs->expiration != rhs->expiration) {
                return lhs->expiration < rhs->expiration;
            }
            return lhs->sequence < rhs->sequence;
        }
    };

    void handleRead();                             // timerfd 可读：触发所有到期定时器
    void resetTimerfd(TimePoint expiration);       // 把 timerfd 的触发时间设为最近到期时间
    std::vector<std::shared_ptr<Timer>> getExpired(TimePoint now);
    void resetTimers(const std::vector<std::shared_ptr<Timer>>& expired, TimePoint now);

    EventLoop* loop_;
    int timerfd_;
    Channel timerfdChannel_;

    // 两个索引：set 按到期时间排序（快速取"已到期"），map 按序号查找（O(1) cancel）
    std::set<std::shared_ptr<Timer>, TimerCompare> timers_;
    std::unordered_map<int64_t, std::shared_ptr<Timer>> timersById_;
    int64_t nextSequence_;
};
