#include "EventLoop.h"
#include "RpcServer.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <csignal>

std::string add(const std::string& payload) {
    std::istringstream input(payload);
    int lhs = 0;
    int rhs = 0;
    if (!(input >> lhs >> rhs)) {
        throw std::runtime_error("Calculator.Add expects payload like: 3 5");
    }
    return std::to_string(lhs + rhs);
}

std::string repeat(const std::string& payload) {
    return payload;
}

int main() {
    // 屏蔽 SIGPIPE：向已关闭的连接写数据时，内核默认会发 SIGPIPE 直接杀死进程，
    // 这里忽略它，改由 write 返回 EPIPE 错误码，让 TcpConnection 优雅回收连接。
    ::signal(SIGPIPE, SIG_IGN);

    EventLoop loop;
    RpcServer server(&loop, 8080, "MyModuoRpcServer");

    server.registerHandler("Calculator", "Add", add);
    server.registerHandler("Echo", "Repeat", repeat);
    server.setThreadNum(3);
    // 开启空闲连接超时：10 秒无数据的连接会被强制断开
    server.setIdleTimeoutSeconds(10.0);

    std::cout << "RPC server is listening on 0.0.0.0:8080" << std::endl;
    std::cout << "Registered methods: Calculator.Add, Echo.Repeat" << std::endl;
    std::cout << "Idle timeout: 10 seconds" << std::endl;

    server.start();
    loop.loop();
    return 0;
}
