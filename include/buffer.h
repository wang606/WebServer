#ifndef BUFFER_H
#define BUFFER_H

#include <cerrno>
#include <string>
#include <sys/uio.h>
#include <unistd.h>
#include <vector>

class Buffer {
public:
    Buffer(int size); 
    ~Buffer() = default; 

    size_t readable_bytes() const { return write_pos_ - read_pos_; }
    size_t writable_bytes() const { return data_.size() - write_pos_; }
    const char* begin() const { return data_.data() + read_pos_; }
    const char* end() const { return data_.data() + write_pos_; }
    void retrieve(size_t len); 
    void append(const char* str, size_t len); 
    void ensure_writable_bytes(size_t len); 

    ssize_t read_fd(int fd, int* saved_errno); 
    ssize_t write_fd(int fd, int* saved_errno); 

private:
    std::vector<char> data_; 
    size_t read_pos_; 
    size_t write_pos_; 
}; 

#endif // BUFFER_H