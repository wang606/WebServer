#include "httpresponse.h"

void HttpResponse::reset() {
	if (file_fd_ != -1) {
		close(file_fd_); 
		file_fd_ = -1; 
	}
	output_buffer_.retrieve(output_buffer_.readable_bytes()); 
	keep_alive_ = false; 
	status_code_ = 200; 
	use_sendfile_ = false; 
	file_offset_ = 0; 
	file_size_ = 0; 
	file_path_.clear(); 
}

std::string HttpResponse::html_escape_text(const std::string& text) {
	std::string escaped; 
	escaped.reserve(text.size()); 
	for (char ch : text) {
		switch (ch) {
			case '&': escaped += "&amp;"; break; 
			case '<': escaped += "&lt;"; break; 
			case '>': escaped += "&gt;"; break; 
			case '"': escaped += "&quot;"; break; 
			default: escaped.push_back(ch); break; 
		}
	}
	return escaped; 
}

std::string HttpResponse::status_text(int status_code) {
	switch (status_code) {
		case 200: return "OK"; 
		case 400: return "Bad Request"; 
		case 403: return "Forbidden"; 
		case 404: return "Not Found"; 
		case 500: return "Internal Server Error"; 
		default: return "OK"; 
	}
}

std::string HttpResponse::mime_type_for_path(const std::string& file_path) {
	const std::filesystem::path path(file_path); 
	const std::string ext = path.extension().string(); 
	if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8"; 
	if (ext == ".css") return "text/css; charset=utf-8"; 
	if (ext == ".js") return "application/javascript; charset=utf-8"; 
	if (ext == ".json") return "application/json; charset=utf-8"; 
	if (ext == ".png") return "image/png"; 
	if (ext == ".jpg" || ext == ".jpeg" || ext == ".jfif") return "image/jpeg"; 
	if (ext == ".gif") return "image/gif"; 
	if (ext == ".webp") return "image/webp"; 
	if (ext == ".svg") return "image/svg+xml"; 
	if (ext == ".mp4") return "video/mp4"; 
	if (ext == ".webm") return "video/webm"; 
	if (ext == ".txt") return "text/plain; charset=utf-8"; 
	return "application/octet-stream"; 
}

std::string HttpResponse::normalize_request_path(const std::string& request_path) {
	if (request_path.empty() || request_path == "/") return "/index.html"; 
	if (request_path.back() == '/') return request_path + "index.html"; 
	return request_path; 
}

bool HttpResponse::is_safe_path(const std::string& request_path) {
	return request_path.find("..") == std::string::npos && request_path.find('\\') == std::string::npos; 
}

bool HttpResponse::open_file(const std::string& file_path) {
	struct stat st {}; 
	if (stat(file_path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false; 
	file_fd_ = open(file_path.c_str(), O_RDONLY); 
	if (file_fd_ == -1) return false; 
	file_size_ = st.st_size; 
	file_offset_ = 0; 
	file_path_ = file_path; 
	use_sendfile_ = true; 
	return true; 
}

void HttpResponse::build_headers(size_t content_length, const std::string& content_type) {
	std::ostringstream oss; 
	oss << "HTTP/1.1 " << status_code_ << ' ' << status_text(status_code_) << "\r\n"; 
	oss << "Server: WebServer\r\n"; 
	oss << "Content-Length: " << content_length << "\r\n"; 
	oss << "Content-Type: " << content_type << "\r\n"; 
	oss << "Connection: " << (keep_alive_ ? "keep-alive" : "close") << "\r\n"; 
	oss << "\r\n"; 
	const std::string headers = oss.str(); 
	output_buffer_.append(headers.data(), headers.size()); 
}

bool HttpResponse::build_error_fallback(const std::string& root_dir, int status_code) {
	status_code_ = status_code; 
	const std::filesystem::path error_page = std::filesystem::path(root_dir) / "error.html"; 
	if (open_file(error_page.string())) {
		build_headers(static_cast<size_t>(file_size_), mime_type_for_path(file_path_)); 
		return true; 
	}

	std::ostringstream body; 
	body << "<html><head><meta charset=\"utf-8\"><title>" << status_code << "</title></head><body>"; 
	body << "<h1>" << status_code << ' ' << html_escape_text(status_text(status_code)) << "</h1>"; 
	body << "</body></html>"; 
	return prepare_inline_response(status_code, body.str()); 
}

bool HttpResponse::prepare_file_response(const std::string& root_dir, const std::string& request_path) {
	const bool keep_alive = keep_alive_; 
	reset(); 
	keep_alive_ = keep_alive; 
	const std::string normalized = normalize_request_path(request_path); 
	if (!is_safe_path(normalized)) return build_error_fallback(root_dir, 403); 

	const std::filesystem::path root(root_dir); 
	std::filesystem::path target = root / normalized.substr(1); 
    if (target.extension().empty()) target += ".html"; 
    if (open_file(target.string())) {
        status_code_ = 200; 
        build_headers(static_cast<size_t>(file_size_), mime_type_for_path(file_path_)); 
        return true; 
    } else return build_error_fallback(root_dir, 404); 
}

bool HttpResponse::prepare_inline_response(int status_code, const std::string& body, const std::string& content_type) {
	if (file_fd_ != -1) {
		close(file_fd_); 
		file_fd_ = -1; 
	}
	status_code_ = status_code; 
	use_sendfile_ = false; 
	file_offset_ = 0; 
	file_size_ = 0; 
	build_headers(body.size(), content_type); 
	output_buffer_.append(body.data(), body.size()); 
	return true; 
}

bool HttpResponse::send(int fd) {
	while (output_buffer_.readable_bytes() > 0) {
		int saved_errno = 0; 
		const ssize_t n = output_buffer_.write_fd(fd, &saved_errno); 
		if (n < 0) return saved_errno == EAGAIN || saved_errno == EWOULDBLOCK; 
		if (n == 0) break; 
	}

	if (use_sendfile_ && file_fd_ != -1) {
		while (file_offset_ < file_size_) {
			const ssize_t n = sendfile(fd, file_fd_, &file_offset_, static_cast<size_t>(file_size_ - file_offset_)); 
			if (n > 0) continue; 
			if (n == 0) break; 
			if (errno == EAGAIN || errno == EWOULDBLOCK) return true; 
			return false; 
		}
	}

	return done(); 
}

bool HttpResponse::done() const {
	return output_buffer_.readable_bytes() == 0 && (!use_sendfile_ || file_offset_ >= file_size_); 
}
