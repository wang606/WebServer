#ifndef WEBSERVER_H
#define WEBSERVER_H

#include "logger.h"
#include "sqlconnpool.h"
#include "sqlconnraii.h"
#include "threadpool.h"
#include "timer.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

class WebServer {
public:
    WebServer(
        uint16_t port, 
        std::string root_dir, 
        // 日志文件路径、日志级别
        const std::string& log_filepath, 
        Logger::Level log_level, 
        // 线程池大小
        size_t thread_pool_size, 
        // 数据库连接池配置
        const SqlConnInfo& sql_conn_info, 
        // 连接超时时间（秒）
        std::chrono::seconds timeout
    ); 
    ~WebServer(); 
    void start(); 

private:
    bool set_non_blocking(int fd); 

    void accept_clients(); 
    void handle_read(int fd); 
    void handle_write(int fd); 
    void close_connection(int fd); 
    void handle_timeouts(); 

    bool running_ { false }; 
    int epoll_fd_ { -1 }; 
    int listen_fd_ { -1 }; 
    uint16_t port_; 
    std::string root_dir_; 
    Logger logger_; 
    ThreadPool thread_pool_; 
    SqlConnPool sql_conn_pool_; 
    Timer timer_; 
}; 

#endif // WEBSERVER_H