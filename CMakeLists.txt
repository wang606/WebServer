cmake_minimum_required(VERSION 3.15)
project(WebServer)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(webserver
    src/main.cpp
    src/buffer.cpp
    src/http.cpp
    src/httprequest.cpp
    src/httpresponse.cpp
    src/logger.cpp
    src/sqlconnpool.cpp
    src/threadpool.cpp
    src/timer.cpp
    src/webserver.cpp)
target_include_directories(webserver PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(webserver PRIVATE pthread mysqlclient)
