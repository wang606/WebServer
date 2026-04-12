#ifndef SQLCONNPOOL_H
#define SQLCONNPOOL_H

#include <condition_variable>
#include <mutex>
#include <mysql/mysql.h>
#include <queue>
#include <string>

struct SqlConnInfo {
    std::string host; 
    int port; 
    std::string user; 
    std::string password; 
    std::string db_name; 
    int conn_size; 
};

class SqlConnPool {
public:
    SqlConnPool() = default; 
    ~SqlConnPool() { ClosePool(); }; 
    SqlConnPool(const SqlConnPool&) = delete; 
    SqlConnPool& operator=(const SqlConnPool&) = delete; 

    bool init(const SqlConnInfo& conn_info); 
    MYSQL* GetConn(); 
    void FreeConn(MYSQL* conn); 
    void ClosePool(); 
    int GetFreeConnCount(); 

private:
    bool is_close_ = true; 
    SqlConnInfo conn_info_; 
    std::mutex mtx_; 
    std::condition_variable cv_; 
    std::queue<MYSQL*> conn_queue_; 
}; 

#endif // SQLCONNPOOL_H