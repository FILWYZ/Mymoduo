// src/TcpConnection.cc
#include "TcpConnection.h"
#include "Channel.h"
#include "EventLoop.h"
#include <unistd.h>
#include <sys/socket.h>
#include <cerrno>
#include <iostream>

TcpConnection::TcpConnection(EventLoop* loop, const std::string& nameArg, int sockfd)
    : loop_(loop),
      name_(nameArg),
      state_(kConnecting),
      reading_(true),
      socketFd_(sockfd),
      channel_(new Channel(loop, sockfd)) {
    
    // 给专属 Channel 绑定事件回调
    channel_->setReadCallback(std::bind(&TcpConnection::handleRead, this));
    channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
    channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
    channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
}

TcpConnection::~TcpConnection() {
    ::close(socketFd_); // 销毁时彻底关闭文件描述符
}

void TcpConnection::handleRead() {
    int savedErrno = 0;
    // 1. 调用 Buffer 封装的 readFd 机制，高效读入数据
    ssize_t n = inputBuffer_.readFd(channel_->fd(), &savedErrno);
    
    if (n > 0) {
        // 2. 读到了数据，强行提炼生命周期，向上传递给应用层用户写好的业务回调
        if (messageCallback_) {
            messageCallback_(shared_from_this(), &inputBuffer_);
        }
    } else if (n == 0) {
        // 3. 对端关闭（FIN 包），引发优雅关闭
        handleClose();
    } else {
        // 4. 出错
        handleError();
    }
}

void TcpConnection::handleWrite() {
    if (channel_->isWriting()) {
        // 把 outputBuffer_ 里的剩余数据写出到网络 Socket
        ssize_t n = ::write(channel_->fd(), outputBuffer_.peek(), outputBuffer_.readableBytes());
        if (n > 0) {
            outputBuffer_.retrieve(n);
            if (outputBuffer_.readableBytes() == 0) {
                // 如果数据已经完全写完，立刻注销写事件，防止 epoll 的 LT 模式造成死循环空触发
                channel_->disableWriting();
            }
        } else {
            std::cerr << "TcpConnection::handleWrite error" << std::endl;
        }
    }
}

void TcpConnection::handleClose() {
    setState(kDisconnected);
    channel_->disableAll(); // 摘除所有感兴趣的事件

    std::shared_ptr<TcpConnection> connPtr(shared_from_this());
    if (connectionCallback_) connectionCallback_(connPtr); // 通知连接断开
    if (closeCallback_) closeCallback_(connPtr); // 执行 TcpServer 传递过来的清理动作
}

void TcpConnection::handleError() {
    std::cerr << "TcpConnection fd=" << channel_->fd() << " handle error" << std::endl;
}

void TcpConnection::send(const std::string& buf) {
    if (state_ == kConnected) {
        if (loop_->isInLoopThread()) {
            sendInLoop(buf);
        } else {
            // 如果不在同一个线程，通过前面设计的 runInLoop 跨线程调度，保证线程安全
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

    // 如果一次性没写完，说明内核写缓冲区满了，剩下的数据必须寄存在应用层 outputBuffer_ 中
    if (!faultError && remaining > 0) {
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

void TcpConnection::connectEstablished() {
    setState(kConnected);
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
