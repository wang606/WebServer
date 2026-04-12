#ifndef LOG_H
#define LOG_H

#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

class Logger {
public:
    enum class Level { Debug, Info, Warn, Error }; 

    explicit Logger() = default; 
    ~Logger(); 
    Logger(const Logger&) = delete; 
    Logger& operator=(const Logger&) = delete; 

    bool init(const std::string& filePath, const Level level); 
    void debug(const std::string& line) { log(Level::Debug, line); }
    void info(const std::string& line) { log(Level::Info, line); }
    void warn(const std::string& line) { log(Level::Warn, line); }
    void error(const std::string& line) { log(Level::Error, line); }

private:
    void log(Level level, const std::string& line); 
    void run(); 

    bool stop_ = true; 
    Level level_; 
    std::mutex mtx_; 
    std::condition_variable cv_; 
    std::queue<std::pair<Level, std::string>> que_; 
    std::thread worker_; 
    std::ofstream output_; 
}; 

#endif // LOG_H