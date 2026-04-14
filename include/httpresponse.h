#ifndef HTTPRESPONSE_H
#define HTTPRESPONSE_H

#include "buffer.h"
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <sstream>
#include <string>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <unistd.h>

class HttpResponse {
public:
	HttpResponse() = default; 
	~HttpResponse() { reset(); }

	HttpResponse(const HttpResponse&) = delete; 
	HttpResponse& operator=(const HttpResponse&) = delete; 

	void reset(); 
	void set_keep_alive(bool keep_alive) { keep_alive_ = keep_alive; }

	bool prepare_file_response(const std::string& root_dir, const std::string& request_path); 
	bool prepare_inline_response(int status_code, const std::string& body, const std::string& content_type = "text/html; charset=utf-8"); 
	bool send(int fd); 

	bool done() const; 
	bool keep_alive() const { return keep_alive_; }
	int status_code() const { return status_code_; }

private:
    static std::string html_escape_text(const std::string& text); 
	static std::string status_text(int status_code); 
	static std::string mime_type_for_path(const std::string& file_path); 
	static std::string normalize_request_path(const std::string& request_path); 
	static bool is_safe_path(const std::string& request_path); 

	bool build_error_fallback(const std::string& root_dir, int status_code); 
	void build_headers(size_t content_length, const std::string& content_type); 
	bool open_file(const std::string& file_path); 

	Buffer output_buffer_ { 8192 }; 
	bool keep_alive_ { false }; 
	int status_code_ { 200 }; 
	bool use_sendfile_ { false }; 
	int file_fd_ { -1 }; 
	off_t file_offset_ { 0 }; 
	off_t file_size_ { 0 }; 
	std::string file_path_; 
};

#endif // HTTPRESPONSE_H
