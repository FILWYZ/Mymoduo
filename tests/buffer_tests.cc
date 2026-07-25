#include "Buffer.h"

#include <cassert>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

namespace {

void testAppendRetrieve() {
    Buffer buffer;
    assert(buffer.readableBytes() == 0);
    assert(buffer.writableBytes() == Buffer::kInitialSize);

    const std::string payload = "hello mymuduo";
    buffer.append(payload.data(), payload.size());

    assert(buffer.readableBytes() == payload.size());
    assert(buffer.retrieveAsString(5) == "hello");
    assert(buffer.retrieveAllAsString() == " mymuduo");
    assert(buffer.readableBytes() == 0);
}

void testReadFd() {
    int fds[2];
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);

    const std::string payload(4096, 'x');
    assert(::write(fds[0], payload.data(), payload.size()) ==
           static_cast<ssize_t>(payload.size()));

    Buffer buffer;
    int savedErrno = 0;
    const ssize_t n = buffer.readFd(fds[1], &savedErrno);

    assert(n == static_cast<ssize_t>(payload.size()));
    assert(savedErrno == 0);
    assert(buffer.retrieveAllAsString() == payload);

    ::close(fds[0]);
    ::close(fds[1]);
}

}  // namespace

int main() {
    testAppendRetrieve();
    testReadFd();
    return 0;
}
