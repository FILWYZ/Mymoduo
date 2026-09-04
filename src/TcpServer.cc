// src/TcpServer.cc
#include "TcpServer.h"
#include <iostream>

TcpServer::TcpServer(EventLoop* loop, int port, const std::string& nameArg)
    : loop_(loop),
      name_(nameArg),
      acceptor_(new Acceptor(loop, port)),
      threadPool_(new EventLoopThreadPool(loop, nameArg)),
      started_(0),
      nextConnId_(1),
      idleTimeoutSeconds_(0.0) {

    // 关键纽带：当有新客户端连接时，Acceptor 会呼叫 TcpServer 的 newConnection
    acceptor_->setNewConnectionCallback(
        std::bind(&TcpServer::newConnection, this, std::placeholders::_1, std::placeholders::_2)
    );
}

TcpServer::~TcpServer() {
    // 优雅释放所有活跃连接
    for (auto& item : connections_) {
        std::shared_ptr<TcpConnection> conn(item.second);
        item.second.reset();
        // 让连接所属的子线程去自己内部注销并断开
        conn->getLoop()->runInLoop(std::bind(&TcpConnection::connectDestroyed, conn));
    }
}

void TcpServer::setThreadNum(int numThreads) {
    threadPool_->setThreadNum(numThreads);
}

void TcpServer::setIdleTimeoutSeconds(double seconds) {
    idleTimeoutSeconds_ = seconds;
}

void TcpServer::start() {
    if (started_++ == 0) {
        threadPool_->start(); // 启动子线程池
        // 让主线程的 Acceptor 开始挂上 epoll 监听端口
        loop_->runInLoop(std::bind(&Acceptor::listen, acceptor_.get()));

        // 若开启了空闲超时，则用一个周期定时器在主线程 MainLoop 中扫描所有连接
        if (idleTimeoutSeconds_ > 0.0) {
            loop_->runEvery(idleTimeoutSeconds_,
                            std::bind(&TcpServer::checkIdleConnections, this));
        }
    }
}

void TcpServer::checkIdleConnections() {
    // 本函数由 MainLoop 定时调用，connections_ 只在 MainLoop 线程被增删，因此无需加锁
    int64_t now = TcpConnection::nowMs();
    int64_t timeoutMs = static_cast<int64_t>(idleTimeoutSeconds_ * 1000.0);

    for (const auto& item : connections_) {
        const std::shared_ptr<TcpConnection>& conn = item.second;
        // 距上次收到数据的间隔超过阈值，即视为"空闲连接"，强制关闭。
        // 只负责触发 forceClose（幂等），真正的路由表清理由 removeConnectionInLoop 完成，
        // 避免这里直接 erase 与 close 回调的 erase 抢资源、产生重复删除。
        if (now - conn->lastActiveMs() >= timeoutMs) {
            std::cout << "TcpServer idle timeout, close [" << conn->name()
                      << "] lastActive=" << conn->lastActiveMs() << std::endl;
            conn->forceClose();
        }
    }
}

// 当有新客户端连接时的硬核逻辑
void TcpServer::newConnection(int sockfd, const std::string& ipPort) {
    // 1. 轮询选择一个子线程的 SubLoop
    EventLoop* ioLoop = threadPool_->getNextLoop();
    
    // 2. 为该连接生成一个独一无二的名称
    char buf[64];
    snprintf(buf, sizeof(buf), "-%s#%d", ipPort.c_str(), nextConnId_++);
    std::string connName = name_ + buf;

    std::cout << "TcpServer::newConnection [" << name_ << "] - new connection [" 
              << connName << "] from " << ipPort << " assigned to subLoop thread." << std::endl;

    // 3. 实例化连接对象，让它绑定属于它的 ioLoop
    std::shared_ptr<TcpConnection> conn(new TcpConnection(ioLoop, connName, sockfd));
    connections_[connName] = conn;

    // 4. 把应用层的用户业务回调灌注进这条连接中
    conn->setConnectionCallback(connectionCallback_);
    conn->setMessageCallback(messageCallback_);
    
    // 5. 绑定底层连接关闭的清理动作（这条回调给 TcpServer 自己用）
    conn->setCloseCallback(std::bind(&TcpServer::removeConnection, this, std::placeholders::_1));

    // 6. 跨线程通知子线程：你可以把这个连接的 fd 注册进你自己的 epoll 中了
    ioLoop->runInLoop(std::bind(&TcpConnection::connectEstablished, conn));
}

void TcpServer::removeConnection(const std::shared_ptr<TcpConnection>& conn) {
    // 强行把清理工作切换回主线程 MainLoop 运行，因为 connections_ 路由表不是线程安全的
    loop_->runInLoop(std::bind(&TcpServer::removeConnectionInLoop, this, conn));
}

void TcpServer::removeConnectionInLoop(const std::shared_ptr<TcpConnection>& conn) {
    connections_.erase(conn->name()); // 从主路由表里移除
    EventLoop* ioLoop = conn->getLoop();
    // 让子线程去彻底注销底层 fd 
    ioLoop->queueInLoop(std::bind(&TcpConnection::connectDestroyed, conn));
}
