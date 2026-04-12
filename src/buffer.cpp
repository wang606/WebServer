#include "buffer.h"

Buffer::Buffer(int size) : data_(size), read_pos_(0), write_pos_(0) {}

void Buffer::retrieve(size_t len) {
    if (len < readable_bytes()) {
        read_pos_ += len; 
    } else {
        read_pos_ = 0; 
        write_pos_ = 0; 
    }
}

void Buffer::append(const char* str, size_t len) {
    ensure_writable_bytes(len); 
    std::copy(str, str + len, data_.data() + write_pos_); 
    write_pos_ += len; 
}

void Buffer::ensure_writable_bytes(size_t len) {
    if (writable_bytes() < len) {
        if (read_pos_ + writable_bytes() >= len) {
            std::copy(data_.data() + read_pos_, data_.data() + write_pos_, data_.data()); 
            write_pos_ -= read_pos_; 
            read_pos_ = 0; 
        } else {
            data_.resize(write_pos_ + len); 
        }
    }
}

ssize_t Buffer::read_fd(int fd, int* saved_errno) {
    char buf[65536]; 
    iovec iov[2]; 
    iov[0].iov_base = data_.data() + write_pos_; 
    iov[0].iov_len = data_.size() - write_pos_; 
    iov[1].iov_base = buf; 
    iov[1].iov_len = sizeof(buf); 
    ssize_t n = readv(fd, iov, 2); 
    if (n < 0) {
        *saved_errno = errno; 
    } else if (static_cast<size_t>(n) <= data_.size() - write_pos_) {
        write_pos_ += n; 
    } else {
        write_pos_ = data_.size(); 
    }
    return n; 
}

ssize_t Buffer::write_fd(int fd, int* saved_errno) {
    ssize_t n = write(fd, data_.data() + read_pos_, readable_bytes()); 
    if (n < 0) {
        *saved_errno = errno; 
    } else {
        read_pos_ += n; 
        if (read_pos_ == write_pos_) {
            read_pos_ = 0; 
            write_pos_ = 0; 
        }
    }
    return n; 
}
