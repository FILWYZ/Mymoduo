// src/Logger.cc
#include "Logger.h"
#include <iostream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::setLogLevel(int level) {
    logLevel_ = level;
}

// 核心写日志函数：打印时自动附带系统当前时间与日志级别标签
void Logger::log(std::string msg) {
    // 1. 获取当前系统时间
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");

    // 2. 打印日志级别前缀
    switch (logLevel_) {
        case INFO:
            std::cout << "[INFO ]";
            break;
        case ERROR:
            std::cout << "[ERROR]";
            break;
        case FATAL:
            std::cout << "[FATAL]";
            break;
        case DEBUG:
            std::cout << "[DEBUG]";
            break;
    }

    // 3. 规整格式并输出
    std::cout << " [" << ss.str() << "] : " << msg << std::endl;

    // 4. 如果是 FATAL 级别的错误，按照网络库规范，应该中断程序并 dump 栈信息
    if (logLevel_ == FATAL) {
        std::abort();
    }
}