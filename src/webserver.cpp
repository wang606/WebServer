#include "webserver.h"

WebServer::WebServer(uint16_t port, std::string root_dir, 
    const std::string& log_filepath, Logger::Level log_level, 
    size_t thread_pool_size, const SqlConnInfo& sql_conn_info, 
    std::chrono::seconds timeout)
    : port_(port), root_dir_(std::move(root_dir)), 
      thread_pool_(thread_pool_size), timer_(timeout) {
    // 初始化异步日志系统
    if (!logger_.init(log_filepath, log_level)) {
        std::cerr << "Failed to initialize logger!" << std::endl;
        exit(1);
    }
    // 初始化数据库连接池
    if (!sql_conn_pool_.init(sql_conn_info)) {
        logger_.error("Failed to initialize SQL connection pool!");
        exit(1);
    }
    // 创建监听套接字
    listen_fd_ = socket(AF_INET, SOCK_STREAM, 0); 
    if (listen_fd_ == -1) {
        logger_.error("Socket creation failed!"); 
        exit(1); 
    }
    // 设置套接字选项，允许地址复用
    int opt = 1; 
    if (setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        logger_.error("Set socket options failed!"); 
        exit(1); 
    }
    // 设置监听套接字为非阻塞模式
    if (!set_non_blocking(listen_fd_)) {
        logger_.error("Set non-blocking failed!"); 
        exit(1); 
    }
    // 绑定套接字到指定端口
    struct sockaddr_in server_addr; 
    server_addr.sin_family = AF_INET; 
    server_addr.sin_addr.s_addr = INADDR_ANY; 
    server_addr.sin_port = htons(8080); 
    if (bind(listen_fd_, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        logger_.error("Bind socket failed!"); 
        close(listen_fd_); 
        exit(1);
    }
    // 开始监听
    if (listen(listen_fd_, 5) == -1) {
        logger_.error("Listen failed!"); 
        close(listen_fd_); 
        exit(1); 
    }
    // 创建epoll实例
    epoll_fd_ = epoll_create1(0); 
    if (epoll_fd_ == -1) {
        logger_.error("Epoll creation failed!"); 
        close(listen_fd_); 
        exit(1); 
    }
    // 将监听套接字添加到epoll实例中
    epoll_event ev; 
    ev.events = EPOLLRDHUP | EPOLLIN; 
    ev.data.fd = listen_fd_; 
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, listen_fd_, &ev) == -1) {
        logger_.error("Epoll control failed!"); 
        close(listen_fd_); 
        close(epoll_fd_); 
        exit(1); 
    }
    logger_.info("Web server initialized successfully!"); 
    running_ = true; 
}

WebServer::~WebServer() {
    
}

void WebServer::start() {
    std::vector<epoll_event> events(1024); 
    while (running_) {
        int num_events = epoll_wait(epoll_fd_, events.data(), events.size(), 100); 
        for (int i = 0; i < num_events; ++i) {
            int fd = events[i].data.fd; 
            uint32_t event_flags = events[i].events; 
            if (fd == listen_fd_) {
                // 处理新的客户端连接
                accept_clients(); 
            } else if (event_flags & (EPOLLRDHUP | EPOLLHUP | EPOLLERR)) {
                // 处理客户端断开连接
                close_connection(fd); 
            } else if (event_flags & EPOLLIN) {
                // 处理客户端请求
                handle_read(fd); 
            } else if (event_flags & EPOLLOUT) {
                // 处理客户端响应
                handle_write(fd); 
            }
        }
    }
}

bool WebServer::set_non_blocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0); 
    if (flags == -1) {
        logger_.error("Get file flags failed!"); 
        return false; 
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        logger_.error("Set non-blocking failed!"); 
        return false; 
    }
    return true; 
}
