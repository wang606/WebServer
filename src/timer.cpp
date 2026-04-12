#include "timer.h"

Timer::Timer(std::chrono::seconds timeout) : timeout_(timeout) {}

void Timer::refresh(int fd) {
    std::lock_guard<std::mutex> lock(mtx_); 
    auto expire = std::chrono::steady_clock::now() + timeout_; 
    // 如果距离上次刷新时间过短，则不更新过期时间，避免频繁刷新导致性能问题
    if (timer_map_[fd] + timeout_ / 4 < expire) {
        timer_map_[fd] = expire; 
        timer_que_.emplace(expire, fd); 
    }
}

std::vector<int> Timer::expire(std::chrono::steady_clock::time_point now) {
    std::lock_guard<std::mutex> lock(mtx_); 
    std::vector<int> expired; 
    while (!timer_que_.empty() && timer_que_.front().first <= now) {
        auto [expire, fd] = timer_que_.front(); 
        timer_que_.pop(); 
        if (timer_map_[fd] <= expire) {
            expired.push_back(fd); 
            timer_map_.erase(fd); 
        }
    }
    return expired;
}
