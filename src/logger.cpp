#include "logger.h"

namespace {
    using namespace std; 
    using namespace std::chrono; 

    string currentTimestamp() {
        const auto now = system_clock::now();
        const auto nowTime = system_clock::to_time_t(now);
        const auto millis = duration_cast<milliseconds>(now.time_since_epoch()) % seconds(1);
        tm localTime{};
        localtime_r(&nowTime, &localTime);
        ostringstream oss;
        oss << put_time(&localTime, "%F %T") << '.' << setw(3) << setfill('0') << millis.count();
        return oss.str();
    }
}

bool Logger::init(const std::string& filePath, const Level level) {
    if (!stop_) return false; 
    level_ = level; 
    std::filesystem::path path(filePath); 
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path()); 
    output_.open(path, std::ios::app); 
    if (!output_.is_open()) return false; 
    stop_ = false; 
    worker_ = std::thread([this]() { run(); }); 
    return true; 
}

Logger::~Logger() {
    {
        std::lock_guard<std::mutex> lock(mtx_); 
        stop_ = true; 
    }
    cv_.notify_all(); 
    if (worker_.joinable()) {
        worker_.join(); 
    }
    if (output_.is_open()) {
        output_.flush(); 
        output_.close(); 
    }
}

void Logger::log(Level level, const std::string& line) {
    if (stop_) return; 
    if (level < level_) return; 
    {
        std::lock_guard<std::mutex> lock(mtx_); 
        que_.push({ level, line }); 
    }
    cv_.notify_one(); 
}

void Logger::run() {
    while (true) {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this]() { return stop_ || !que_.empty(); });
        while (!que_.empty()) {
            const auto [level, line] = que_.front(); 
            que_.pop(); 
            lock.unlock(); 
            const char* level_str = nullptr; 
            switch (level) {
                case Level::Debug: level_str = " [DEBUG] "; break; 
                case Level::Info: level_str = " [INFO ] "; break; 
                case Level::Warn: level_str = " [WARN ] "; break; 
                case Level::Error: level_str = " [ERROR] "; break; 
            };
            if (output_.is_open())
                output_ << "[" << currentTimestamp() << "]" << level_str << line << std::endl;
            lock.lock();
        }
        output_.flush(); 
        if (stop_) break; 
    }
}
