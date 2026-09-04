#pragma once

#include "RpcMessage.h"
#include <cstdint>
#include <string>

class RpcClient {
public:
    RpcClient(const std::string& host, int port);
    ~RpcClient();

    bool connect();
    bool call(const std::string& service,
              const std::string& method,
              const std::string& payload,
              std::string* response,
              std::string* error);

private:
    bool readOne(RpcMessage* message);

    std::string host_;
    int port_;
    int sockfd_;
    uint64_t nextId_;
};
