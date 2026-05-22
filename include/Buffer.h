// include/Buffer.h
#pragma once

#include <vector>
#include <string>
#include <algorithm>
#include <cassert>

class Buffer {
public:
    static const size_t kCheapPrepend = 8;
    static const size_t kInitialSize = 1024;

    explicit Buffer(size_t initialSize = kInitialSize)
        : buffer_(kCheapPrepend + initialSize),
          readerIndex_(kCheapPrepend),
          writerIndex_(kCheapPrepend) {
    }

    // 可读的字节数
    size_t readableBytes() const { return writerIndex_ - readerIndex_; }
    // 可写的字节数
    size_t writableBytes() const { return buffer_.size() - writerIndex_; }
    // 头部的预留空闲字节数
    size_t prependableBytes() const { return readerIndex_; }

    // 返回可读数据的首地址
    const char* peek() const { return begin() + readerIndex_; }

    // 移动可读指针（消费数据）
    void retrieve(size_t len) {
        if (len < readableBytes()) {
            readerIndex_ += len;
        } else {
            retrieveAll();
        }
    }

    void retrieveAll() {
        readerIndex_ = kCheapPrepend;
        writerIndex_ = kCheapPrepend;
    }

    // 把可读数据一揽子转换成 string 提取出来
    std::string retrieveAllAsString() {
        return retrieveAsString(readableBytes());
    }

    std::string retrieveAsString(size_t len) {
        assert(len <= readableBytes());
        std::string result(peek(), len);
        retrieve(len);
        return result;
    }

    // 确保内部有足够的空间写数据
    void ensureWritableBytes(size_t len) {
        if (writableBytes() < len) {
            makeSpace(len);
        }
    }

    // 向缓冲区添加数据
    void append(const char* data, size_t len) {
        ensureWritableBytes(len);
        std::copy(data, data + len, beginWrite());
        writerIndex_ += len;
    }

    char* beginWrite() { return begin() + writerIndex_; }
    const char* beginWrite() const { return begin() + writerIndex_; }

    // 从套接字读取数据的核心函数
    ssize_t readFd(int fd, int* savedErrno);

private:
    char* begin() { return &*buffer_.begin(); }
    const char* begin() const { return &*buffer_.begin(); }

    // 空间挪移与扩容机制
    void makeSpace(size_t len) {
        if (writableBytes() + prependableBytes() < len + kCheapPrepend) {
            // 剩余总空间不够，必须对 vector 扩容
            buffer_.resize(writerIndex_ + len);
        } else {
            // 空间够用，只是前部有空闲，把没读的数据往前挪一挪
            size_t readable = readableBytes();
            std::copy(begin() + readerIndex_, begin() + writerIndex_, begin() + kCheapPrepend);
            readerIndex_ = kCheapPrepend;
            writerIndex_ = readerIndex_ + readable;
        }
    }

    std::vector<char> buffer_;
    size_t readerIndex_;
    size_t writerIndex_;
};