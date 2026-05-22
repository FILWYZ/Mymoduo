// example/main.cc
#include "TcpServer.h"
#include "EventLoop.h"
#include "TcpConnection.h"
#include "Buffer.h"
#include <iostream>

class EchoServer {
public:
    EchoServer(EventLoop* loop, int port)
        : server_(loop, port, "MyMuduoEchoServer") {
        
        // 1. 注册连接建立与断开的回调
        server_.setConnectionCallback(
            std::bind(&EchoServer::onConnection, this, std::placeholders::_1)
        );

        // 2. 注册收到客户端消息的回调
        server_.setMessageCallback(
            std::bind(&EchoServer::onMessage, this, std::placeholders::_1, std::placeholders::_2)
        );

        // 3. 设置工作子线程数量（开启 3 个子线程 Reactor，外加 1 个主线程 Reactor）
        server_.setThreadNum(3);
    }

    void start() {
        server_.start();
    }

private:
    // 连接建立或断开的状态响应
    void onConnection(const std::shared_ptr<TcpConnection>& conn) {
        if (conn->connected()) {
            std::cout << "Client online: " << conn->name() << std::endl;
        } else {
            std::cout << "Client offline: " << conn->name() << std::endl;
        }
    }

    // 核心业务：回显逻辑
    void onMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buf) {
        // 从底层输入缓冲区拿出所有收到的字符串
        std::string msg = buf->retrieveAllAsString();
        std::cout << "Received data from " << conn->name() << " -> " << msg;
        
        // 原封不动发回去
        conn->send(msg);
    }

    TcpServer server_;
};

int main() {
    EventLoop loop;
    EchoServer server(&loop, 8080); // 监听 8080 端口

    std::cout << "EchoServer is starting on port 8080..." << std::endl;
    server.start(); // 发动机启动
    loop.loop();    // 主线程大循环开启

    return 0;
}
