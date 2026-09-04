#pragma once

#include "Buffer.h"
#include "RpcMessage.h"
#include "TcpConnection.h"
#include "TcpServer.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

class EventLoop;

class RpcServer {
public:
    using Handler = std::function<std::string(const std::string& payload)>;

    RpcServer(EventLoop* loop, int port, const std::string& name);

    void setThreadNum(int numThreads);
    void setIdleTimeoutSeconds(double seconds);
    void registerHandler(const std::string& service, const std::string& method, Handler handler);
    void start();

private:
    void onConnection(const std::shared_ptr<TcpConnection>& conn);
    void onMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buffer);
    void handleRequest(const std::shared_ptr<TcpConnection>& conn, const RpcMessage& request);
    std::string makeKey(const std::string& service, const std::string& method) const;

    TcpServer server_;
    std::unordered_map<std::string, Handler> handlers_;
};
