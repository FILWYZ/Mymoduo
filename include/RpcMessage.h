#pragma once

#include <cstdint>
#include <string>

struct RpcMessage {
    enum Type : uint8_t {
        kRequest = 0,
        kResponse = 1,
        kError = 2
    };

    uint64_t id = 0;
    Type type = kRequest;
    std::string service;
    std::string method;
    std::string payload;
    std::string error;
};
