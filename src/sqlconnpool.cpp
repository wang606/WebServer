#include "sqlconnpool.h"

bool SqlConnPool::init(const SqlConnInfo& conn_info) {
    conn_info_ = conn_info; 
    mysql_library_init(0, nullptr, nullptr); 
    for (int i = 0; i < conn_info_.conn_size; i++) {
        MYSQL* conn = mysql_init(nullptr); 
        if (!conn) return false; 
        conn = mysql_real_connect(
            conn, 
            conn_info_.host.c_str(), 
            conn_info_.user.c_str(), 
            conn_info_.password.c_str(), 
            conn_info_.db_name.c_str(), 
            conn_info_.port, 
            nullptr, 
            0
        ); 
        if (!conn) return false; 
        conn_queue_.push(conn); 
    }
    is_close_ = false; 
    return true; 
}

MYSQL* SqlConnPool::GetConn() {
    std::unique_lock<std::mutex> lock(mtx_); 
    cv_.wait(lock, [this]() { return !conn_queue_.empty() || is_close_; }); 
    if (is_close_) return nullptr; 
    MYSQL* conn = conn_queue_.front(); 
    conn_queue_.pop(); 
    return conn; 
}

void SqlConnPool::FreeConn(MYSQL* conn) {
    if (!conn) return; 
    {
        std::lock_guard<std::mutex> lock(mtx_); 
        conn_queue_.push(conn); 
    }
    cv_.notify_one(); 
}

void SqlConnPool::ClosePool() {
    {
        std::lock_guard<std::mutex> lock(mtx_); 
        is_close_ = true; 
        while (!conn_queue_.empty()) {
            MYSQL* conn = conn_queue_.front(); 
            mysql_close(conn); 
            conn_queue_.pop(); 
        }
    }
    cv_.notify_all(); 
    mysql_library_end(); 
}

int SqlConnPool::GetFreeConnCount() {
    std::lock_guard<std::mutex> lock(mtx_); 
    return conn_queue_.size(); 
}
