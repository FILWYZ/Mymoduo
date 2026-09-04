// src/Acceptor.cc
#include "Acceptor.h"
#include "EventLoop.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <iostream>

// 辅助函数：创建非阻塞的监听套接字
int createNonblockingOrDie() {
    int ret = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);
    if (ret < 0) {
        std::cerr << "Acceptor socket create failed" << std::endl;
    }
    return ret;
}

Acceptor::Acceptor(EventLoop* loop, int port)
    : loop_(loop),
      acceptFd_(createNonblockingOrDie()),
      acceptChannel_(loop, acceptFd_),
      listenning_(false),
      idleFd_(::open("/dev/null", O_RDONLY | O_CLOEXEC)) {

    // 设置端口复用 SO_REUSEADDR
    int optval = 1;
    ::setsockopt(acceptFd_, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

    // 绑定地址与端口
    struct sockaddr_in addr;
    ::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY); // 监听任意可用网卡
    addr.sin_port = htons(port);

    if (::bind(acceptFd_, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "Acceptor bind port:" << port << " failed" << std::endl;
    }

    // 核心绑定：当监听套接字触发可读事件时，调用 handleRead
    acceptChannel_.setReadCallback(std::bind(&Acceptor::handleRead, this));
}

Acceptor::~Acceptor() {
    acceptChannel_.disableAll();
    acceptChannel_.remove();
    ::close(acceptFd_);
    ::close(idleFd_);
}

void Acceptor::listen() {
    listenning_ = true;
    if (::listen(acceptFd_, SOMAXCONN) < 0) {
        std::cerr << "Acceptor listen failed" << std::endl;
    }
    // 正式把负责监听的 Channel 注册进主线程的 epoll
    acceptChannel_.enableReading();
}

void Acceptor::handleRead() {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);

    // ET 场景：一次可读可能积压了多个连接，必须循环 accept 直到 EAGAIN 才算"清空"
    while (true) {
        ::memset(&addr, 0, sizeof(addr));
        len = sizeof(addr);
        int connfd = ::accept4(acceptFd_, (struct sockaddr*)&addr, &len,
                               SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (connfd >= 0) {
            if (newConnectionCallback_) {
                // 拼接客户端的 IP 和 端口，方便打日志和做标识
                char buf[64] = {0};
                ::inet_ntop(AF_INET, &addr.sin_addr, buf, sizeof(buf));
                std::string ipPort = std::string(buf) + ":" + std::to_string(ntohs(addr.sin_port));

                // 执行回调，把这个新连接塞给大管家 TcpServer 去做多线程派发
                newConnectionCallback_(connfd, ipPort);
            } else {
                ::close(connfd);
            }
            continue;
        }

        // 出错处理
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            break; // 队列已清空，正常结束
        } else if (errno == EMFILE || errno == ENFILE) {
            // 进程 fd 耗尽：借用 idleFd_ 的位置 accept 一个新连接并立刻关闭，避免 listen fd
            // 因 EMFILE 反复触发可读事件导致 CPU 忙轮询，同时保留服务继续运行的能力
            ::close(idleFd_);
            int fallback = ::accept(acceptFd_, nullptr, nullptr);
            if (fallback >= 0) ::close(fallback);
            idleFd_ = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
            break;
        } else {
            std::cerr << "Acceptor accept error, errno=" << errno << std::endl;
            break;
        }
    }
}
