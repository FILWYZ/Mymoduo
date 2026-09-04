// src/TimerQueue.cc
#include "TimerQueue.h"
#include "EventLoop.h"
#include <sys/timerfd.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <limits>

namespace {

// 创建非阻塞 + close-on-exec 的 timerfd（单调时钟，不受系统时间调整影响）
int createTimerfd() {
    int fd = ::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (fd < 0) {
        std::cerr << "timerfd_create error" << std::endl;
    }
    return fd;
}

} // namespace

TimerQueue::TimerQueue(EventLoop* loop)
    : loop_(loop),
      timerfd_(createTimerfd()),
      timerfdChannel_(loop, timerfd_),
      nextSequence_(1) {
    // 到点后 timerfd 可读，交给 handleRead 统一处理
    timerfdChannel_.setReadCallback(std::bind(&TimerQueue::handleRead, this));
    timerfdChannel_.enableReading();
}

TimerQueue::~TimerQueue() {
    timerfdChannel_.disableAll();
    timerfdChannel_.remove();
    ::close(timerfd_);
}

int64_t TimerQueue::addTimer(TimerCallback cb, TimePoint when, double interval) {
    auto timer = std::make_shared<Timer>(std::move(cb), when, interval, nextSequence_++);

    // 如果新定时器比当前最早到期的还早，需要提前 timerfd 的触发时间
    bool earliest = timers_.empty() || when < (*timers_.begin())->expiration;

    timers_.insert(timer);
    timersById_[timer->sequence] = timer;

    if (earliest) {
        resetTimerfd(when);
    }
    return timer->sequence;
}

void TimerQueue::cancel(int64_t timerId) {
    auto it = timersById_.find(timerId);
    if (it == timersById_.end()) {
        return; // 不存在或已到期，幂等返回
    }
    std::shared_ptr<Timer> timer = it->second;
    timersById_.erase(it);
    timers_.erase(timer);

    if (!timers_.empty()) {
        resetTimerfd((*timers_.begin())->expiration);
    }
}

void TimerQueue::handleRead() {
    // 读出"自上次读取以来到期的次数"，清空 timerfd 的计数（多次到期合并成一次处理）
    uint64_t expiredCount = 0;
    ssize_t n = ::read(timerfd_, &expiredCount, sizeof(expiredCount));
    if (n != sizeof(expiredCount)) {
        std::cerr << "TimerQueue::handleRead reads " << n << " bytes instead of 8" << std::endl;
        return;
    }

    TimePoint now = std::chrono::steady_clock::now();
    std::vector<std::shared_ptr<Timer>> expired = getExpired(now);

    // 先执行所有到期回调，再重新安排周期性定时器
    for (auto& timer : expired) {
        timer->callback();
    }
    resetTimers(expired, now);
}

std::vector<std::shared_ptr<TimerQueue::Timer>> TimerQueue::getExpired(TimePoint now) {
    std::vector<std::shared_ptr<Timer>> expired;

    // 造一个"到期时间=now、序号=最大"的哨兵，lower_bound 找到第一个严格晚于 now 的定时器，
    // 则 [begin, sentinel) 就是全部已到期的定时器
    auto sentinel = std::make_shared<Timer>(
        TimerCallback(), now, 0.0, std::numeric_limits<int64_t>::max());
    auto end = timers_.lower_bound(sentinel);

    expired.assign(timers_.begin(), end);
    timers_.erase(timers_.begin(), end);

    for (auto& timer : expired) {
        timersById_.erase(timer->sequence);
    }
    return expired;
}

void TimerQueue::resetTimers(const std::vector<std::shared_ptr<TimerQueue::Timer>>& expired, TimePoint now) {
    for (auto& timer : expired) {
        if (timer->repeat()) {
            timer->restart(now);
            timers_.insert(timer);
            timersById_[timer->sequence] = timer;
        }
    }
    if (!timers_.empty()) {
        resetTimerfd((*timers_.begin())->expiration);
    }
}

void TimerQueue::resetTimerfd(TimePoint expiration) {
    TimePoint now = std::chrono::steady_clock::now();
    // timerfd_settime 需要相对时间；至少 100 微秒，避免触发时间已经过去
    long long micros =
        std::chrono::duration_cast<std::chrono::microseconds>(expiration - now).count();
    if (micros < 100) {
        micros = 100;
    }

    struct itimerspec newValue;
    std::memset(&newValue, 0, sizeof(newValue));
    newValue.it_value.tv_sec = micros / 1000000;
    newValue.it_value.tv_nsec = (micros % 1000000) * 1000;

    if (::timerfd_settime(timerfd_, 0, &newValue, nullptr) < 0) {
        std::cerr << "timerfd_settime error" << std::endl;
    }
}
