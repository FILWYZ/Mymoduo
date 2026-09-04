#pragma once

#include "Buffer.h"
#include "RpcMessage.h"
#include <string>
#include <vector>

class RpcCodec {
public:
    static std::string encode(const RpcMessage& message);
    static bool decode(Buffer* buffer, std::vector<RpcMessage>* messages);

private:
    static bool parseBody(const std::string& body, RpcMessage* message);
};
