#include "timer.h"

Timer::Timer(std::chrono::seconds timeout) : timeout_(timeout) {}

void Timer::refresh(int fd) {
    std::lock_guard<std::mutex> lock(mtx_); 
    auto expire = std::chrono::steady_clock::now() + timeout_; 
    auto it = timer_map_.find(fd); 
    // 只有当fd不在map中，或者新的过期时间比旧的过期时间提前至少timeout_/4时，才更新计时器
    if (it == timer_map_.end() || it->second + timeout_ / 4 < expire) {
        timer_map_[fd] = expire; 
        timer_que_.emplace(expire, fd); 
    }
}

void Timer::remove(int fd) {
    std::lock_guard<std::mutex> lock(mtx_); 
    timer_map_.erase(fd); 
}

std::vector<int> Timer::expire(std::chrono::steady_clock::time_point now) {
    std::lock_guard<std::mutex> lock(mtx_); 
    std::vector<int> expired; 
    while (!timer_que_.empty() && timer_que_.front().first <= now) {
        auto [expire, fd] = timer_que_.front(); 
        timer_que_.pop(); 
        auto it = timer_map_.find(fd);
        // 只有当map中存在fd，并且过期时间不晚于当前过期时间时，才认为该fd过期
        if (it != timer_map_.end() && it->second <= expire) {
            expired.push_back(fd); 
            timer_map_.erase(it); 
        }
    }
    return expired;
}
