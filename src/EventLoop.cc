// src/EventLoop.cc
#include "EventLoop.h"
#include "Poller.h"
#include "EPollPoller.h"
#include "Channel.h"
#include "TimerQueue.h"
#include <sys/eventfd.h>
#include <unistd.h>
#include <iostream>

// 经典非阻塞 eventfd 创建函数
int createEventfd() {
    int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (evtfd < 0) {
        std::cerr << "eventfd error" << std::endl;
    }
    return evtfd;
}

EventLoop::EventLoop()
    : looping_(false),
      quit_(false),
      threadId_(std::this_thread::get_id()),
      poller_(new EPollPoller(this)),
      wakeupFd_(createEventfd()),
      wakeupChannel_(new Channel(this, wakeupFd_)),
      timerQueue_(new TimerQueue(this)),
      callingPendingFunctors_(false) {

    // 绑定唤醒通道的读回调
    wakeupChannel_->setReadCallback(std::bind(&EventLoop::handleRead, this));
    // 监听可读事件，将其注册进 epoll
    wakeupChannel_->enableReading();
}

EventLoop::~EventLoop() {
    wakeupChannel_->disableAll();
    wakeupChannel_->remove();
    ::close(wakeupFd_);
}

void EventLoop::loop() {
    looping_ = true;
    quit_ = false;

    while (!quit_) {
        activeChannels_.clear();
        
        // 监听两类 fd：网络 I/O 的 fd，以及用于跨线程唤醒的 wakeupFd_
        poller_->poll(10000, &activeChannels_);

        for (Channel* channel : activeChannels_) {
            channel->handleEvent();
        }

        // 执行其他线程塞进来的异步任务（比如 MainLoop 指派的新连接任务）
        doPendingFunctors();
    }
    looping_ = false;
}

void EventLoop::quit() {
    quit_ = true;
    // 如果是其他线程调用了 quit，必须将其唤醒，否则它可能卡在 poll 中无法退出
    if (!isInLoopThread()) {
        wakeup();
    }
}

void EventLoop::runInLoop(Functor cb) {
    if (isInLoopThread()) {
        cb(); // 如果是本线程，直接调用
    } else {
        queueInLoop(std::move(cb)); // 外地线程，塞进队列
    }
}

void EventLoop::queueInLoop(Functor cb) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pendingFunctors_.push_back(std::move(cb));
    }

    // 如果不在本线程，或者当前本线程正在处理任务队列（处理期间可能又有新任务加入），都需要唤醒
    if (!isInLoopThread() || callingPendingFunctors_) {
        wakeup();
    }
}

void EventLoop::wakeup() {
    uint64_t one = 1;
    // 跨线程唤醒的精髓：向 eventfd 写入 8 字节数据，触发可读事件，打破 epoll_wait 的阻塞
    ssize_t n = ::write(wakeupFd_, &one, sizeof(one));
    if (n != sizeof(one)) {
        std::cerr << "EventLoop::wakeup() writes " << n << " bytes instead of 8" << std::endl;
    }
}

void EventLoop::handleRead() {
    uint64_t one = 1;
    ssize_t n = ::read(wakeupFd_, &one, sizeof(one)); // 清空计数器，防止电平一直触发
    if (n != sizeof(one)) {
        std::cerr << "EventLoop::handleRead() reads " << n << " bytes instead of 8" << std::endl;
    }
}

void EventLoop::doPendingFunctors() {
    std::vector<Functor> functors;
    callingPendingFunctors_ = true;

    // 极其硬核的优化点：用 swap 减小锁的粒度！
    // 绝不能在遍历执行任务的时候占着锁，否则其他线程调用 queueInLoop 会被死死卡住
    {
        std::lock_guard<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }

    for (const auto& functor : functors) {
        functor();
    }
    callingPendingFunctors_ = false;
}

int64_t EventLoop::runAt(TimePoint when, Functor cb) {
    return timerQueue_->addTimer(std::move(cb), when, 0.0);
}

int64_t EventLoop::runAfter(double delay, Functor cb) {
    TimePoint when = std::chrono::steady_clock::now() +
                     std::chrono::duration_cast<TimePoint::duration>(
                         std::chrono::duration<double>(delay));
    return timerQueue_->addTimer(std::move(cb), when, 0.0);
}

int64_t EventLoop::runEvery(double interval, Functor cb) {
    TimePoint when = std::chrono::steady_clock::now() +
                     std::chrono::duration_cast<TimePoint::duration>(
                         std::chrono::duration<double>(interval));
    return timerQueue_->addTimer(std::move(cb), when, interval);
}

void EventLoop::cancel(int64_t timerId) {
    timerQueue_->cancel(timerId);
}

void EventLoop::updateChannel(Channel* channel) { poller_->updateChannel(channel); }
void EventLoop::removeChannel(Channel* channel) { poller_->removeChannel(channel); }
bool EventLoop::hasChannel(Channel* channel) { return poller_->hasChannel(channel); }