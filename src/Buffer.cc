// src/Buffer.cc
#include "Buffer.h"
#include <cerrno>
#include <sys/uio.h>
#include <unistd.h>

ssize_t Buffer::readFd(int fd, int* savedErrno) {
    char extrabuf[65536]; // 栈上分配 64KB 的临时空间
    struct iovec vec[2];
    
    const size_t writable = writableBytes();
    
    // 第一块缓冲区：直接指向当前 Buffer 的可写区域
    vec[0].iov_base = beginWrite();
    vec[0].iov_len = writable;
    
    // 第二块缓冲区：指向栈上的临时空间
    vec[1].iov_base = extrabuf;
    vec[1].iov_len = sizeof(extrabuf);

    // 如果 Buffer 本身的空间很充足，就不需要往第二块缓冲区读了
    const int iovcnt = (writable < sizeof(extrabuf)) ? 2 : 1;
    const ssize_t n = ::readv(fd, vec, iovcnt);
    
    if (n < 0) {
        *savedErrno = errno;
    } else if (static_cast<size_t>(n) <= writable) {
        // 读到的数据没超过第一块缓冲区，说明 Buffer 的空间够装
        writerIndex_ += n;
    } else {
        // 溢出了，第一块满了，剩下的进了 extrabuf
        writerIndex_ = buffer_.size();
        append(extrabuf, n - writable); // 触发 makeSpace 自动扩容并追加
    }
    return n;
}
