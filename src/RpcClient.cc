#include "RpcClient.h"
#include "Buffer.h"
#include "RpcCodec.h"
#include <cstring>
#include <iostream>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

RpcClient::RpcClient(const std::string& host, int port)
    : host_(host),
      port_(port),
      sockfd_(-1),
      nextId_(1) {
}

RpcClient::~RpcClient() {
    if (sockfd_ >= 0) {
        ::close(sockfd_);
    }
}

bool RpcClient::connect() {
    struct addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo* result = nullptr;
    std::string port = std::to_string(port_);
    int ret = ::getaddrinfo(host_.c_str(), port.c_str(), &hints, &result);
    if (ret != 0) {
        std::cerr << "RpcClient resolve failed: " << host_
                  << ", " << gai_strerror(ret) << std::endl;
        return false;
    }

    for (struct addrinfo* rp = result; rp != nullptr; rp = rp->ai_next) {
        sockfd_ = ::socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (sockfd_ < 0) {
            continue;
        }
        if (::connect(sockfd_, rp->ai_addr, rp->ai_addrlen) == 0) {
            ::freeaddrinfo(result);
            return true;
        }
        ::close(sockfd_);
        sockfd_ = -1;
    }

    ::freeaddrinfo(result);
    std::cerr << "RpcClient connect failed: " << host_ << ":" << port_ << std::endl;
    return false;
}

bool RpcClient::call(const std::string& service,
                     const std::string& method,
                     const std::string& payload,
                     std::string* response,
                     std::string* error) {
    RpcMessage request;
    request.id = nextId_++;
    request.type = RpcMessage::kRequest;
    request.service = service;
    request.method = method;
    request.payload = payload;

    std::string frame = RpcCodec::encode(request);
    const char* data = frame.data();
    size_t remaining = frame.size();
    while (remaining > 0) {
        ssize_t n = ::write(sockfd_, data, remaining);
        if (n <= 0) {
            if (error) *error = "write request failed";
            return false;
        }
        data += n;
        remaining -= n;
    }

    RpcMessage reply;
    while (readOne(&reply)) {
        if (reply.id != request.id) {
            continue;
        }
        if (reply.type == RpcMessage::kResponse) {
            if (response) *response = reply.payload;
            return true;
        }
        if (error) *error = reply.error;
        return false;
    }

    if (error) *error = "read response failed";
    return false;
}

bool RpcClient::readOne(RpcMessage* message) {
    Buffer buffer;
    while (true) {
        std::vector<RpcMessage> messages;
        if (!RpcCodec::decode(&buffer, &messages)) {
            return false;
        }
        if (!messages.empty()) {
            *message = messages.front();
            return true;
        }

        int savedErrno = 0;
        ssize_t n = buffer.readFd(sockfd_, &savedErrno);
        if (n <= 0) {
            return false;
        }
    }
}
