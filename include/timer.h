#ifndef TIMER_H
#define TIMER_H

#include <chrono>
#include <mutex>
#include <queue>
#include <unordered_map>
#include <vector>

class Timer {
public:
    explicit Timer(std::chrono::seconds timeout); 
    void refresh(int fd); 
    void remove(int fd); 
    std::vector<int> expire(std::chrono::steady_clock::time_point now); 

private:
    std::mutex mtx_; 
    std::chrono::seconds timeout_; 
    std::queue<std::pair<std::chrono::steady_clock::time_point, int>> timer_que_; 
    std::unordered_map<int, std::chrono::steady_clock::time_point> timer_map_; 
}; 

#endif // TIMER_H