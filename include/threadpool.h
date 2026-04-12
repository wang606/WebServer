#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <thread>

class ThreadPool {
public:
    explicit ThreadPool(size_t threadCount); 
    ~ThreadPool(); 

    ThreadPool(const ThreadPool&) = delete; 
    ThreadPool& operator=(const ThreadPool&) = delete; 

    template<typename Fn, typename... Args>
    auto enqueue(Fn&& fn, Args&&... args)
        -> std::future<typename std::invoke_result_t<Fn, Args...>> {
        using ReturnType = typename std::invoke_result_t<Fn, Args...>; 
        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<Fn>(fn), std::forward<Args>(args)...)); 
        std::future<ReturnType> future = task->get_future(); 
        {
            std::lock_guard<std::mutex> lock(mtx_); 
            tasks_.emplace([task]() { (*task)(); }); 
        }
        cv_.notify_one(); 
        return future; 
    }

private:
    void workerLoop(); 

    bool stop_ = false; 
    std::mutex mtx_; 
    std::condition_variable cv_; 
    std::vector<std::thread> workers_; 
    std::queue<std::function<void()>> tasks_; 
}; 

#endif // THREADPOOL_H