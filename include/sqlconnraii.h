#ifndef SQLCONNRAII_H
#define SQLCONNRAII_H

#include "sqlconnpool.h"

class SqlConnRAII {
public:
    explicit SqlConnRAII(SqlConnPool& conn_pool)
        : conn_pool_(conn_pool) {
        conn_ = conn_pool_.GetConn(); 
    }

    ~SqlConnRAII() {
        if (conn_) conn_pool_.FreeConn(conn_);
    }

    SqlConnRAII(const SqlConnRAII&) = delete; 
    SqlConnRAII& operator=(const SqlConnRAII&) = delete; 

    SqlConnRAII(SqlConnRAII&& other) noexcept
        : conn_(other.conn_), conn_pool_(other.conn_pool_) {
        other.conn_ = nullptr; 
    }

    SqlConnRAII& operator=(SqlConnRAII&& other) noexcept {
        if (this != &other) {
            if (conn_) conn_pool_.FreeConn(conn_); 
            conn_ = other.conn_; 
            other.conn_ = nullptr; 
        }
        return *this; 
    }

    MYSQL* getConn() const { return conn_; }

private:
    MYSQL* conn_ { nullptr }; 
    SqlConnPool& conn_pool_; 
}; 

#endif // SQLCONNRAII_H