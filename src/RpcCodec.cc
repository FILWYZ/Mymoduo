#include "RpcCodec.h"
#include <arpa/inet.h>
#include <cstring>

namespace {

uint64_t hostToNetwork64(uint64_t value) {
    uint32_t high = htonl(static_cast<uint32_t>(value >> 32));
    uint32_t low = htonl(static_cast<uint32_t>(value & 0xffffffff));
    return (static_cast<uint64_t>(low) << 32) | high;
}

uint64_t networkToHost64(uint64_t value) {
    uint32_t high = ntohl(static_cast<uint32_t>(value >> 32));
    uint32_t low = ntohl(static_cast<uint32_t>(value & 0xffffffff));
    return (static_cast<uint64_t>(low) << 32) | high;
}

void appendUint32(std::string* out, uint32_t value) {
    uint32_t net = htonl(value);
    out->append(reinterpret_cast<const char*>(&net), sizeof(net));
}

void appendUint64(std::string* out, uint64_t value) {
    uint64_t net = hostToNetwork64(value);
    out->append(reinterpret_cast<const char*>(&net), sizeof(net));
}

void appendString(std::string* out, const std::string& value) {
    appendUint32(out, static_cast<uint32_t>(value.size()));
    out->append(value);
}

bool readUint32(const char** cursor, const char* end, uint32_t* value) {
    if (end - *cursor < static_cast<int>(sizeof(uint32_t))) {
        return false;
    }
    uint32_t net = 0;
    std::memcpy(&net, *cursor, sizeof(net));
    *cursor += sizeof(net);
    *value = ntohl(net);
    return true;
}

bool readUint64(const char** cursor, const char* end, uint64_t* value) {
    if (end - *cursor < static_cast<int>(sizeof(uint64_t))) {
        return false;
    }
    uint64_t net = 0;
    std::memcpy(&net, *cursor, sizeof(net));
    *cursor += sizeof(net);
    *value = networkToHost64(net);
    return true;
}

bool readString(const char** cursor, const char* end, std::string* value) {
    uint32_t len = 0;
    if (!readUint32(cursor, end, &len)) {
        return false;
    }
    if (end - *cursor < static_cast<int>(len)) {
        return false;
    }
    value->assign(*cursor, len);
    *cursor += len;
    return true;
}

} // namespace

std::string RpcCodec::encode(const RpcMessage& message) {
    std::string body;
    appendUint64(&body, message.id);
    body.push_back(static_cast<char>(message.type));
    appendString(&body, message.service);
    appendString(&body, message.method);
    appendString(&body, message.payload);
    appendString(&body, message.error);

    std::string frame;
    appendUint32(&frame, static_cast<uint32_t>(body.size()));
    frame.append(body);
    return frame;
}

bool RpcCodec::decode(Buffer* buffer, std::vector<RpcMessage>* messages) {
    while (buffer->readableBytes() >= sizeof(uint32_t)) {
        uint32_t bodyLen = 0;
        std::memcpy(&bodyLen, buffer->peek(), sizeof(bodyLen));
        bodyLen = ntohl(bodyLen);

        if (buffer->readableBytes() < sizeof(uint32_t) + bodyLen) {
            break;
        }

        buffer->retrieve(sizeof(uint32_t));
        std::string body = buffer->retrieveAsString(bodyLen);

        RpcMessage message;
        if (!parseBody(body, &message)) {
            return false;
        }
        messages->push_back(message);
    }
    return true;
}

bool RpcCodec::parseBody(const std::string& body, RpcMessage* message) {
    const char* cursor = body.data();
    const char* end = cursor + body.size();

    if (!readUint64(&cursor, end, &message->id)) {
        return false;
    }
    if (cursor == end) {
        return false;
    }
    message->type = static_cast<RpcMessage::Type>(*cursor++);
    if (!readString(&cursor, end, &message->service)) {
        return false;
    }
    if (!readString(&cursor, end, &message->method)) {
        return false;
    }
    if (!readString(&cursor, end, &message->payload)) {
        return false;
    }
    if (!readString(&cursor, end, &message->error)) {
        return false;
    }
    return cursor == end;
}
