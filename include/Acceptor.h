// include/Acceptor.h
#pragma once

#include "NonCopyable.h"
#include "Channel.h"
#include <functional>

class EventLoop;

class Acceptor : public NonCopyable {
public:
    using NewConnectionCallback = std::function<void(int sockfd, const std::string& ipPort)>;

    Acceptor(EventLoop* loop, int port);
    ~Acceptor();

    void setNewConnectionCallback(const NewConnectionCallback& cb) { 
        newConnectionCallback_ = cb; 
    }

    bool listenning() const { return listenning_; }
    void listen();

private:
    void handleRead(); // 监听 fd 可读时的内部回调（即有新连接到来）

    EventLoop* loop_;  // 一定是主线程的 MainLoop
    int acceptFd_;     // 监听套接字
    Channel acceptChannel_;
    NewConnectionCallback newConnectionCallback_; // 拿到了新 fd 后，通知 TcpServer 的回调
    bool listenning_;

    // 兜底空闲 fd：当进程 fd 耗尽(EMFILE)时，临时 close 它腾出一个位置，accept 一个新连接后立刻
    // close 掉新连接，再重新打开占位，从而让监听 fd 仍能正常 accept 后续连接（经典 idle-fd 技巧）
    int idleFd_;
};