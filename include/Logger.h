// include/Logger.h
#pragma once

#include "NonCopyable.h"
#include <string>

// 定义日志级别
enum LogLevel {
    INFO,
    ERROR,
    FATAL,
    DEBUG
};

// 单例模式的日志器
class Logger : public NonCopyable {
public:
    // 获取唯一的单例实例
    static Logger& instance();
    
    // 设置日志级别
    void setLogLevel(int level);
    
    // 写日志的接口
    void log(std::string msg);

private:
    Logger() : logLevel_(INFO) {} // 默认级别为 INFO
    int logLevel_;
};

// 宏定义：给用户提供一行流格式的便捷调用（类似 LOG_INFO("message: %d", 100);）
// 这里我们先用最简单直接的字符串拼接，方便和原项目对接
#define LOG_INFO(logMsgFormat, ...) \
    do { \
        Logger& logger = Logger::instance(); \
        char buf[1024] = {0}; \
        snprintf(buf, sizeof(buf), logMsgFormat, ##__VA_ARGS__); \
        logger.setLogLevel(INFO); \
        logger.log(buf); \
    } while(0)

#define LOG_ERROR(logMsgFormat, ...) \
    do { \
        Logger& logger = Logger::instance(); \
        char buf[1024] = {0}; \
        snprintf(buf, sizeof(buf), logMsgFormat, ##__VA_ARGS__); \
        logger.setLogLevel(ERROR); \
        logger.log(buf); \
    } while(0)

#define LOG_FATAL(logMsgFormat, ...) \
    do { \
        Logger& logger = Logger::instance(); \
        char buf[1024] = {0}; \
        snprintf(buf, sizeof(buf), logMsgFormat, ##__VA_ARGS__); \
        logger.setLogLevel(FATAL); \
        logger.log(buf); \
    } while(0)

#ifdef MU_DEBUG
#define LOG_DEBUG(logMsgFormat, ...) \
    do { \
        Logger& logger = Logger::instance(); \
        char buf[1024] = {0}; \
        snprintf(buf, sizeof(buf), logMsgFormat, ##__VA_ARGS__); \
        logger.setLogLevel(DEBUG); \
        logger.log(buf); \
    } while(0)
#else
#define LOG_DEBUG(logMsgFormat, ...)
#endif