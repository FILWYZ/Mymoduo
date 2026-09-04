// src/TcpConnection.cc
#include "TcpConnection.h"
#include "Channel.h"
#include "EventLoop.h"
#include <unistd.h>
#include <sys/socket.h>
#include <cerrno>
#include <chrono>
#include <iostream>

TcpConnection::TcpConnection(EventLoop* loop, const std::string& nameArg, int sockfd)
    : loop_(loop),
      name_(nameArg),
      state_(kConnecting),
      reading_(true),
      socketFd_(sockfd),
      channel_(new Channel(loop, sockfd)),
      lastActiveMs_(0) {

    // 给专属 Channel 绑定事件回调
    channel_->setReadCallback(std::bind(&TcpConnection::handleRead, this));
    channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
    channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
    channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
}

TcpConnection::~TcpConnection() {
    ::close(socketFd_); // 销毁时彻底关闭文件描述符
}

int64_t TcpConnection::nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

void TcpConnection::handleRead() {
    int savedErrno = 0;
    // ET 模式必须循环读，直到读不到数据（EAGAIN）或对端关闭，否则会丢事件、丢数据
    while (true) {
        ssize_t n = inputBuffer_.readFd(channel_->fd(), &savedErrno);
        if (n > 0) {
            refreshActiveTime();
            if (messageCallback_) {
                messageCallback_(shared_from_this(), &inputBuffer_);
            }
            continue;
        } else if (n == 0) {
            handleClose(); // 对端关闭（FIN）
            return;
        } else {
            if (savedErrno == EAGAIN || savedErrno == EWOULDBLOCK) {
                break; // 已读干，正常结束本次读
            }
            handleError(); // 真实读错误
            return;
        }
    }
}

void TcpConnection::handleWrite() {
    if (channel_->isWriting()) {
        // 把 outputBuffer_ 里的剩余数据写出到网络 Socket
        ssize_t n = ::write(channel_->fd(), outputBuffer_.peek(), outputBuffer_.readableBytes());
        if (n > 0) {
            outputBuffer_.retrieve(n);
            if (outputBuffer_.readableBytes() == 0) {
                // 数据全部写完，立刻注销写事件，防止 epoll 反复触发写事件造成空转
                channel_->disableWriting();
            }
        } else if (n == 0) {
            handleClose(); // 对端已关闭
        } else {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                std::cerr << "TcpConnection::handleWrite error, errno=" << errno << std::endl;
                handleClose(); // 写错误（如 EPIPE/ECONNRESET）后回收连接，避免泄漏
            }
        }
    }
}

void TcpConnection::handleClose() {
    // 幂等保护：close 可能从 read 0 / error / 写失败等多个入口触发
    if (state_ == kDisconnected) {
        return;
    }
    setState(kDisconnected);
    channel_->disableAll(); // 摘除所有感兴趣的事件

    std::shared_ptr<TcpConnection> connPtr(shared_from_this());
    if (connectionCallback_) connectionCallback_(connPtr); // 通知连接断开
    if (closeCallback_) closeCallback_(connPtr);           // 执行 TcpServer 传递过来的清理动作
}

void TcpConnection::handleError() {
    std::cerr << "TcpConnection fd=" << channel_->fd() << " handle error" << std::endl;
    // 出错后主动回收连接，避免"半死"连接长期占用 fd 和内存
    handleClose();
}

void TcpConnection::send(const std::string& buf) {
    if (state_ == kConnected) {
        if (loop_->isInLoopThread()) {
            sendInLoop(buf);
        } else {
            // 如果不在同一个线程，通过 runInLoop 跨线程调度，保证线程安全。
            // 捕获 shared_from_this() 而非裸 this：保证排队的写回调不会在连接对象析构后仍持有野指针
            std::shared_ptr<TcpConnection> self(shared_from_this());
            loop_->runInLoop([self, buf]() {
                self->sendInLoop(buf);
            });
        }
    }
}

void TcpConnection::sendInLoop(const std::string& message) {
    ssize_t nwrote = 0;
    size_t remaining = message.size();
    bool faultError = false;

    // 如果输出缓冲区为空，直接尝试通过 write 一锅端发送
    if (!channel_->isWriting() && outputBuffer_.readableBytes() == 0) {
        nwrote = ::write(channel_->fd(), message.data(), message.size());
        if (nwrote >= 0) {
            remaining = message.size() - nwrote;
        } else {
            nwrote = 0;
            if (errno != EWOULDBLOCK) {
                std::cerr << "TcpConnection::sendInLoop error" << std::endl;
                if (errno == EPIPE || errno == ECONNRESET) faultError = true;
            }
        }
    }

    // 写失败（对端已关闭/RST），主动回收连接，别让它挂在路由表里泄漏
    if (faultError) {
        handleClose();
        return;
    }

    // 如果一次性没写完，说明内核写缓冲区满了，剩下的数据必须寄存在应用层 outputBuffer_ 中
    if (remaining > 0) {
        outputBuffer_.append(message.data() + nwrote, remaining);
        if (!channel_->isWriting()) {
            channel_->enableWriting(); // 注册可写事件，等系统缓冲区空闲了再通知 handleWrite 续写
        }
    }
}

void TcpConnection::shutdown() {
    if (state_ == kConnected) {
        setState(kDisconnecting);
        loop_->runInLoop(std::bind(&TcpConnection::shutdownInLoop, this));
    }
}

void TcpConnection::shutdownInLoop() {
    if (!channel_->isWriting()) {
        ::shutdown(socketFd_, SHUT_WR); // 关闭写端，引发优雅终止逻辑
    }
}

void TcpConnection::forceClose() {
    // 只对处于连接态的连接生效，且通过"先置 Disconnecting"保证幂等
    if (state_ == kConnected) {
        setState(kDisconnecting);
        loop_->queueInLoop(std::bind(&TcpConnection::forceCloseInLoop, shared_from_this()));
    }
}

void TcpConnection::forceCloseInLoop() {
    if (state_ == kConnected || state_ == kDisconnecting) {
        handleClose();
    }
}

void TcpConnection::connectEstablished() {
    setState(kConnected);
    refreshActiveTime();
    channel_->enableReading(); // 挂上 SubLoop 开启读事件监听
    if (connectionCallback_) {
        connectionCallback_(shared_from_this());
    }
}

void TcpConnection::connectDestroyed() {
    if (state_ == kConnected) {
        setState(kDisconnected);
        channel_->disableAll();
    }
    channel_->remove(); // 从 epoll 中彻底注销
}
