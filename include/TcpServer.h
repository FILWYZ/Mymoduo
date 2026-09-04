// include/TcpServer.h
#pragma once

#include "NonCopyable.h"
#include "EventLoop.h"
#include "Acceptor.h"
#include "EventLoopThreadPool.h"
#include "TcpConnection.h"
#include "Buffer.h"
#include <string>
#include <memory>
#include <unordered_map>
#include <functional>
#include <atomic>

class TcpServer : public NonCopyable {
public:
    using ConnectionCallback = std::function<void(const std::shared_ptr<TcpConnection>&)>;
    using MessageCallback = std::function<void(const std::shared_ptr<TcpConnection>&, Buffer*)>;

    TcpServer(EventLoop* loop, int port, const std::string& nameArg);
    ~TcpServer();

    // 设置底层工作子线程的数量
    void setThreadNum(int numThreads);

    // 设置空闲连接超时（秒）：超过该时长没有收到数据的连接会被强制关闭；<=0 表示关闭该功能
    void setIdleTimeoutSeconds(double seconds);

    // 开启服务器
    void start();

    // 设置用户层的应用业务回调
    void setConnectionCallback(const ConnectionCallback& cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }

private:
    // Acceptor 发现新连接后的内部响应逻辑
    void newConnection(int sockfd, const std::string& ipPort);
    // 连接断开时的内部清理逻辑
    void removeConnection(const std::shared_ptr<TcpConnection>& conn);
    void removeConnectionInLoop(const std::shared_ptr<TcpConnection>& conn);

    // 主线程 MainLoop 周期扫描所有连接，踢掉空闲超时的连接
    void checkIdleConnections();

    using ConnectionMap = std::unordered_map<std::string, std::shared_ptr<TcpConnection>>;

    EventLoop* loop_; // 主线程的 MainLoop
    const std::string name_;
    
    std::unique_ptr<Acceptor> acceptor_; // 专属监听器
    std::unique_ptr<EventLoopThreadPool> threadPool_; // 专属子线程池

    ConnectionCallback connectionCallback_; // 应用层用户注册的：连接建立/断开回调
    MessageCallback messageCallback_;       // 应用层用户注册的：收到消息读回调

    std::atomic<int> started_;
    int nextConnId_; // 递增的连接计数器
    ConnectionMap connections_; // 大管家维护的所有活跃连接的路由表

    double idleTimeoutSeconds_; // 空闲连接超时阈值（秒），<=0 表示不开启
};
