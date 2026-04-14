#include "webserver.h"

WebServer::WebServer(uint16_t port, std::string root_dir, const std::string& log_filepath, Logger::Level log_level, 
    size_t thread_pool_size, const SqlConnInfo& sql_conn_info, std::chrono::seconds timeout)
    : port_(port), root_dir_(root_dir), thread_pool_(thread_pool_size), timer_(timeout) {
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
    std::memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET; 
    server_addr.sin_addr.s_addr = INADDR_ANY; 
    server_addr.sin_port = htons(port_); 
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
    if (!add_fd_to_epoll(listen_fd_, EPOLLRDHUP | EPOLLIN)) {
        logger_.error("Failed to add listen fd to epoll!"); 
        close(listen_fd_); 
        close(epoll_fd_); 
        exit(1); 
    }
    logger_.info("Web server initialized successfully!"); 
    running_ = true; 
}

WebServer::~WebServer() {
    running_ = false; 
    std::vector<int> fds; 
    {
        std::lock_guard<std::mutex> lock(connections_mtx_); 
        fds.reserve(connections_.size()); 
        for (const auto& [fd, conn] : connections_) {
            fds.push_back(fd); 
        }
    }
    for (int fd : fds) {
        remove_fd_from_epoll(fd); 
        close(fd); 
    }
    if (listen_fd_ != -1) close(listen_fd_); 
    if (epoll_fd_ != -1) close(epoll_fd_); 
}

void WebServer::start() {
    std::vector<epoll_event> events(1024); 
    while (running_) {
        int num_events = epoll_wait(epoll_fd_, events.data(), events.size(), 100); 
        if (num_events < 0) {
            if (errno == EINTR) continue; 
            logger_.error(std::string("epoll_wait failed: ") + std::strerror(errno)); 
            break; 
        }
        for (int i = 0; i < num_events; ++i) {
            int fd = events[i].data.fd; 
            uint32_t event_flags = events[i].events; 
            if (fd == listen_fd_)
                // 处理新的客户端连接
                accept_clients(); 
            else if (event_flags & (EPOLLRDHUP | EPOLLHUP | EPOLLERR))
                // 处理客户端断开连接
                close_connection(fd); 
            else if (event_flags & EPOLLIN)
                // 处理客户端请求
                handle_read(fd); 
            else if (event_flags & EPOLLOUT)
                // 处理客户端响应
                handle_write(fd); 
        }
        handle_timeouts(); 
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

bool WebServer::add_fd_to_epoll(int fd, uint32_t events) {
    epoll_event ev; 
    ev.events = events; 
    ev.data.fd = fd; 
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev) == -1) {
        logger_.error(std::string("epoll add failed: ") + std::strerror(errno)); 
        return false; 
    }
    return true; 
}

bool WebServer::mod_fd_events(int fd, uint32_t events) {
    epoll_event ev; 
    ev.events = events; 
    ev.data.fd = fd; 
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev) == -1) {
        logger_.error(std::string("epoll mod failed: ") + std::strerror(errno)); 
        return false; 
    }
    return true; 
}

bool WebServer::remove_fd_from_epoll(int fd) {
    if (epoll_fd_ == -1) return false; 
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr) == -1) {
        if (errno != EBADF && errno != ENOENT)
            logger_.warn(std::string("epoll del failed: ") + std::strerror(errno)); 
        return false; 
    }
    return true; 
}

std::shared_ptr<HttpConn> WebServer::get_connection(int fd) {
    std::lock_guard<std::mutex> lock(connections_mtx_); 
    auto it = connections_.find(fd); 
    if (it == connections_.end())
        return nullptr; 
    return it->second; 
}

void WebServer::accept_clients() {
    while (true) {
        sockaddr_in client_addr; 
        socklen_t client_len = sizeof(client_addr); 
        int client_fd = accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &client_len); 
        if (client_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break; 
            logger_.error(std::string("accept failed: ") + std::strerror(errno)); 
            break; 
        }
        if (!set_non_blocking(client_fd)) {
            close(client_fd); 
            continue; 
        }
        auto conn = std::make_shared<HttpConn>(client_fd, root_dir_, sql_conn_pool_, logger_); 
        {
            std::lock_guard<std::mutex> lock(connections_mtx_); 
            connections_[client_fd] = conn; 
        }
        timer_.refresh(client_fd); 
        if (!add_fd_to_epoll(client_fd, EPOLLIN | EPOLLRDHUP | EPOLLONESHOT)) {
            std::lock_guard<std::mutex> lock(connections_mtx_); 
            connections_.erase(client_fd); 
            close(client_fd); 
            continue; 
        }
        logger_.info("Accepted client fd=" + std::to_string(client_fd)); 
    }
}

void WebServer::handle_read(int fd) {
    auto conn = get_connection(fd); 
    if (!conn) return; 
    thread_pool_.enqueue([this, conn, fd]() {
        timer_.refresh(fd); 
        auto result = conn->on_read(); 
        switch (result) {
            case HttpConn::ReadResult::NeedMore:
                mod_fd_events(fd, EPOLLIN | EPOLLRDHUP | EPOLLONESHOT); 
                break; 
            case HttpConn::ReadResult::ReadyToWrite:
                mod_fd_events(fd, EPOLLOUT | EPOLLRDHUP | EPOLLONESHOT); 
                break; 
            case HttpConn::ReadResult::Close:
                close_connection(fd); 
                break; 
        }
    });
}

void WebServer::handle_write(int fd) {
    auto conn = get_connection(fd); 
    if (!conn) return; 
    thread_pool_.enqueue([this, conn, fd]() {
        timer_.refresh(fd); 
        auto result = conn->on_write(); 
        switch (result) {
            case HttpConn::WriteResult::NeedMore:
                mod_fd_events(fd, EPOLLOUT | EPOLLRDHUP | EPOLLONESHOT); 
                break; 
            case HttpConn::WriteResult::KeepAlive:
                conn->reset(); 
                mod_fd_events(fd, EPOLLIN | EPOLLRDHUP | EPOLLONESHOT); 
                break; 
            case HttpConn::WriteResult::Close:
                close_connection(fd); 
                break; 
        }
    });
}

void WebServer::close_connection(int fd) {
    std::shared_ptr<HttpConn> conn; 
    {
        std::lock_guard<std::mutex> lock(connections_mtx_); 
        auto it = connections_.find(fd); 
        if (it != connections_.end()) {
            conn = std::move(it->second); 
            connections_.erase(it); 
        }
    }
    if (!conn) return; 
    timer_.remove(fd); 
    remove_fd_from_epoll(fd); 
    close(fd); 
    logger_.info("Closed client fd=" + std::to_string(fd)); 
}

void WebServer::handle_timeouts() {
    auto expired = timer_.expire(std::chrono::steady_clock::now()); 
    for (int fd : expired) close_connection(fd); 
}
