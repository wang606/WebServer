#include "webserver.h"

#include <chrono>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <string>

namespace {
Logger::Level parse_log_level(const std::string& text) {
    if (text == "debug") return Logger::Level::Debug;
    if (text == "warn") return Logger::Level::Warn;
    if (text == "error") return Logger::Level::Error;
    return Logger::Level::Info;
}
}

int main(int argc, char* argv[]) {
    uint16_t port = 8080;
    std::string root_dir = "www";
    std::string log_path = "logs/webserver.log";
    Logger::Level log_level = Logger::Level::Info;
    size_t thread_pool_size = std::max<size_t>(4, std::thread::hardware_concurrency());

    if (argc > 1) {
        port = static_cast<uint16_t>(std::stoi(argv[1]));
    }
    if (argc > 2) {
        root_dir = argv[2];
    }
    if (argc > 3) {
        log_path = argv[3];
    }
    if (argc > 4) {
        log_level = parse_log_level(argv[4]);
    }
    if (argc > 5) {
        thread_pool_size = static_cast<size_t>(std::stoul(argv[5]));
    }

    SqlConnInfo sql_conn_info;
    sql_conn_info.host = std::getenv("WEBSERVER_MYSQL_HOST") ? std::getenv("WEBSERVER_MYSQL_HOST") : "127.0.0.1";
    sql_conn_info.port = std::getenv("WEBSERVER_MYSQL_PORT") ? std::stoi(std::getenv("WEBSERVER_MYSQL_PORT")) : 3306;
    sql_conn_info.user = std::getenv("WEBSERVER_MYSQL_USER") ? std::getenv("WEBSERVER_MYSQL_USER") : "root";
    sql_conn_info.password = std::getenv("WEBSERVER_MYSQL_PASSWORD") ? std::getenv("WEBSERVER_MYSQL_PASSWORD") : "wang606";
    sql_conn_info.db_name = std::getenv("WEBSERVER_MYSQL_DB") ? std::getenv("WEBSERVER_MYSQL_DB") : "webserver";
    sql_conn_info.conn_size = std::getenv("WEBSERVER_MYSQL_POOL_SIZE") ? std::stoi(std::getenv("WEBSERVER_MYSQL_POOL_SIZE")) : 8;

    WebServer server(
        port,
        root_dir,
        log_path,
        log_level,
        thread_pool_size,
        sql_conn_info,
        std::chrono::seconds(30)
    );
    server.start();
    return 0;
}