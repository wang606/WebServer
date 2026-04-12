#include "threadpool.h"

ThreadPool::ThreadPool(size_t threadCount) {
    if (threadCount <= 0)
        threadCount = std::max<size_t>(1, std::thread::hardware_concurrency()); 
    workers_.reserve(threadCount);
    while (threadCount--)
        workers_.emplace_back([this]() { workerLoop(); }); 
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mtx_); 
        stop_ = true; 
    }
    cv_.notify_all(); 
    for (std::thread& worker : workers_)
        if (worker.joinable()) worker.join(); 
}

void ThreadPool::workerLoop() {
    while (true) {
        std::function<void()> task; 
        {
            std::unique_lock<std::mutex> lock(mtx_); 
            cv_.wait(lock, [this]() { return stop_ || !tasks_.empty(); }); 
            if (stop_ && tasks_.empty()) return; 
            task = std::move(tasks_.front()); 
            tasks_.pop(); 
        }
        task(); 
    }
}
