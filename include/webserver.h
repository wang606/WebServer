#ifndef WEBSERVER_H
#define WEBSERVER_H

#include "logger.h"
#include "http.h"
#include "sqlconnpool.h"
#include "sqlconnraii.h"
#include "threadpool.h"
#include "timer.h"
#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <memory>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

class WebServer {
public:
    WebServer(
        // 监听端口、静态文件根目录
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
    bool add_fd_to_epoll(int fd, uint32_t events); 
    bool mod_fd_events(int fd, uint32_t events); 
    bool remove_fd_from_epoll(int fd); 
    std::shared_ptr<HttpConn> get_connection(int fd); 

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
    std::mutex connections_mtx_; 
    std::unordered_map<int, std::shared_ptr<HttpConn>> connections_; 
}; 

#endif // WEBSERVER_H