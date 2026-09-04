#include "RpcServer.h"
#include "RpcCodec.h"
#include <iostream>
#include <vector>

RpcServer::RpcServer(EventLoop* loop, int port, const std::string& name)
    : server_(loop, port, name) {
    server_.setConnectionCallback(
        std::bind(&RpcServer::onConnection, this, std::placeholders::_1));
    server_.setMessageCallback(
        std::bind(&RpcServer::onMessage, this, std::placeholders::_1, std::placeholders::_2));
}

void RpcServer::setThreadNum(int numThreads) {
    server_.setThreadNum(numThreads);
}

void RpcServer::setIdleTimeoutSeconds(double seconds) {
    server_.setIdleTimeoutSeconds(seconds);
}

void RpcServer::registerHandler(const std::string& service,
                                const std::string& method,
                                Handler handler) {
    handlers_[makeKey(service, method)] = std::move(handler);
}

void RpcServer::start() {
    server_.start();
}

void RpcServer::onConnection(const std::shared_ptr<TcpConnection>& conn) {
    std::cout << "[rpc] connection " << (conn->connected() ? "up: " : "down: ")
              << conn->name() << std::endl;
}

void RpcServer::onMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buffer) {
    std::vector<RpcMessage> messages;
    if (!RpcCodec::decode(buffer, &messages)) {
        RpcMessage error;
        error.id = 0;
        error.type = RpcMessage::kError;
        error.error = "bad rpc frame";
        conn->send(RpcCodec::encode(error));
        conn->shutdown();
        return;
    }

    for (const RpcMessage& message : messages) {
        if (message.type == RpcMessage::kRequest) {
            handleRequest(conn, message);
        }
    }
}

void RpcServer::handleRequest(const std::shared_ptr<TcpConnection>& conn,
                              const RpcMessage& request) {
    RpcMessage response;
    response.id = request.id;
    response.type = RpcMessage::kResponse;
    response.service = request.service;
    response.method = request.method;

    auto it = handlers_.find(makeKey(request.service, request.method));
    if (it == handlers_.end()) {
        response.type = RpcMessage::kError;
        response.error = "method not found: " + request.service + "." + request.method;
        conn->send(RpcCodec::encode(response));
        return;
    }

    try {
        response.payload = it->second(request.payload);
    } catch (const std::exception& ex) {
        response.type = RpcMessage::kError;
        response.error = ex.what();
    } catch (...) {
        response.type = RpcMessage::kError;
        response.error = "unknown rpc handler error";
    }

    conn->send(RpcCodec::encode(response));
}

std::string RpcServer::makeKey(const std::string& service, const std::string& method) const {
    return service + "." + method;
}
