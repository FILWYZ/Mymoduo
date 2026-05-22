// include/TcpConnection.h
#pragma once

#include "NonCopyable.h"
#include "Buffer.h"
#include <memory>
#include <string>
#include <functional>
#include <atomic>

class Channel;
class EventLoop;

class TcpConnection : public NonCopyable, public std::enable_shared_from_this<TcpConnection> {
public:
    using ConnectionCallback = std::function<void(const std::shared_ptr<TcpConnection>&)>;
    using CloseCallback = std::function<void(const std::shared_ptr<TcpConnection>&)>;
    using MessageCallback = std::function<void(const std::shared_ptr<TcpConnection>&, Buffer*)>;

    TcpConnection(EventLoop* loop, const std::string& name, int sockfd);
    ~TcpConnection();

    EventLoop* getLoop() const { return loop_; }
    const std::string& name() const { return name_; }
    bool connected() const { return state_ == kConnected; }

    // 发送数据
    void send(const std::string& buf);
    // 断开连接
    void shutdown();

    void setConnectionCallback(const ConnectionCallback& cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void setCloseCallback(const CloseCallback& cb) { closeCallback_ = cb; }

    // 当 TcpServer 接收到新连接后调用
    void connectEstablished();
    // 当连接断开时调用
    void connectDestroyed();

private:
    enum StateE { kConnecting, kConnected, kDisconnecting, kDisconnected };
    void setState(StateE s) { state_ = s; }

    void handleRead();
    void handleWrite();
    void handleClose();
    void handleError();

    void sendInLoop(const std::string& message);
    void shutdownInLoop();

    EventLoop* loop_; // 所属的子子 Loop (SubReactor)
    const std::string name_;
    std::atomic<int> state_;
    bool reading_;

    int socketFd_; // 封装的底层 Socket 描述符
    std::unique_ptr<Channel> channel_;

    // 输入/输出缓冲区
    Buffer inputBuffer_;
    Buffer outputBuffer_;

    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    CloseCallback closeCallback_; // 这是留给 TcpServer / Acceptor 清理资源用的
};