#include "http.h"

namespace {
std::string to_lower(std::string text) {
	std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
		return static_cast<char>(std::tolower(ch)); 
	}); 
	return text; 
}

std::string escape_sql_literal(MYSQL* conn, const std::string& text) {
	std::string escaped; 
	escaped.resize(text.size() * 2 + 1); 
	const unsigned long len = mysql_real_escape_string(conn, escaped.data(), text.c_str(), static_cast<unsigned long>(text.size())); 
	escaped.resize(len); 
	return escaped; 
}
}

HttpConn::HttpConn(int fd, std::string root_dir, SqlConnPool& sql_conn_pool, Logger& logger)
	: fd_(fd), root_dir_(root_dir), sql_conn_pool_(sql_conn_pool), logger_(logger) {}

void HttpConn::reset() {
	request_.reset(); 
	response_.reset(); 
}

bool HttpConn::read_socket() {
	int saved_errno = 0; 
	while (true) {
		ssize_t n = read_buffer_.read_fd(fd_, &saved_errno); 
		if (n > 0) continue; 
		if (n == 0) return false; 
		if (saved_errno == EAGAIN || saved_errno == EWOULDBLOCK) return true; 
		return false; 
	}
}

HttpConn::ReadResult HttpConn::on_read() {
	if (!read_socket()) return ReadResult::Close; 
	return process_request(); 
}

HttpConn::ReadResult HttpConn::process_request() {
	const char* data = read_buffer_.begin(); 
	const size_t data_len = read_buffer_.readable_bytes(); 
	size_t consumed = 0; 
	std::string error; 
	const auto status = request_.parse(data, data_len, consumed, error); 
	if (status == HttpRequest::ParseStatus::Incomplete) {
		return ReadResult::NeedMore; 
	}
	if (status == HttpRequest::ParseStatus::Error) {
		logger_.warn(std::string("Bad request: ") + error); 
		response_.reset(); 
		response_.set_keep_alive(false); 
		response_.prepare_inline_response(400, "<html><body><h1>400 Bad Request</h1></body></html>"); 
		read_buffer_.retrieve(read_buffer_.readable_bytes()); 
		return ReadResult::ReadyToWrite; 
	}

	read_buffer_.retrieve(consumed); 
	response_.reset(); 
	response_.set_keep_alive(request_.keep_alive()); 

	if (request_.method() == HttpRequest::Method::Post &&
		to_lower(request_.path()) == "/register") {
		if (!prepare_auth_response()) {
			return ReadResult::Close; 
		}
		return ReadResult::ReadyToWrite; 
	}

	if (request_.method() == HttpRequest::Method::Post &&
		to_lower(request_.path()) == "/login") {
		if (!prepare_auth_response()) {
			return ReadResult::Close; 
		}
		return ReadResult::ReadyToWrite; 
	}

	if (!prepare_static_response(route_for_request(request_))) {
		logger_.error("Failed to prepare static response for path: " + request_.path()); 
		response_.reset(); 
		response_.set_keep_alive(false); 
		response_.prepare_inline_response(500, "<html><body><h1>500 Internal Server Error</h1></body></html>"); 
	}
	return ReadResult::ReadyToWrite; 
}

bool HttpConn::prepare_static_response(const std::string& request_path) {
	return response_.prepare_file_response(root_dir_, request_path); 
}

bool HttpConn::prepare_auth_response() {
	const std::string username = request_.param("username"); 
	const std::string password = request_.param("password"); 
	if (username.empty() || password.empty()) {
		response_.prepare_file_response(root_dir_, "/error.html"); 
		return true; 
	}

	SqlConnRAII conn_guard(sql_conn_pool_); 
	MYSQL* conn = conn_guard.getConn(); 
	if (!conn) {
		logger_.error("Failed to get MySQL connection"); 
		response_.prepare_file_response(root_dir_, "/error.html"); 
		return true; 
	}

	const std::string escaped_username = escape_sql_literal(conn, username); 
	const std::string escaped_password = escape_sql_literal(conn, password); 
	const std::string method = to_lower(request_.path()); 

	bool success = false;
	if (method == "/login") {
		const std::string query = "SELECT password FROM user WHERE username='" + escaped_username + "' LIMIT 1"; 
		if (mysql_query(conn, query.c_str()) == 0) {
			MYSQL_RES* result = mysql_store_result(conn); 
			if (result) {
				MYSQL_ROW row = mysql_fetch_row(result); 
				if (row && row[0] && escaped_password == row[0]) {
					success = true; 
				}
				mysql_free_result(result); 
			}
		}
	} else if (method == "/register") {
		const std::string check_query = "SELECT username FROM user WHERE username='" + escaped_username + "' LIMIT 1"; 
		if (mysql_query(conn, check_query.c_str()) == 0) {
			MYSQL_RES* result = mysql_store_result(conn); 
			if (result) {
				success = mysql_num_rows(result) == 0; 
				mysql_free_result(result); 
			}
		}
		if (success) {
			const std::string insert_query = "INSERT INTO user(username, password) VALUES('" + escaped_username + "', '" + escaped_password + "')"; 
			success = mysql_query(conn, insert_query.c_str()) == 0; 
		}
	}

	const std::string target = success ? "/welcome.html" : "/error.html"; 
	if (!response_.prepare_file_response(root_dir_, target)) {
		logger_.error("Failed to prepare auth response page: " + target); 
		response_.prepare_inline_response(500, "<html><body><h1>500 Internal Server Error</h1></body></html>"); 
	}
	return true; 
}

HttpConn::WriteResult HttpConn::on_write() {
	if (!response_.send(fd_)) {
		return WriteResult::Close; 
	}
	if (!response_.done()) {
		return WriteResult::NeedMore; 
	}
	return response_.keep_alive() ? WriteResult::KeepAlive : WriteResult::Close; 
}

std::string HttpConn::normalize_path(const std::string& request_path) {
	if (request_path.empty()) {
		return "/index.html"; 
	}
	if (request_path == "/") {
		return "/index.html"; 
	}
	if (request_path == "/gallery") {
		return "/gallery.html"; 
	}
	if (request_path == "/login") {
		return "/login.html"; 
	}
	if (request_path == "/register") {
		return "/register.html"; 
	}
	if (request_path == "/welcome") {
		return "/welcome.html"; 
	}
	if (request_path == "/error") {
		return "/error.html"; 
	}
	return request_path; 
}

std::string HttpConn::route_for_request(const HttpRequest& request) {
	const std::string method = to_lower(request.path());
	if (request.method() == HttpRequest::Method::Get) {
		return normalize_path(request.path()); 
	}
	if (request.method() == HttpRequest::Method::Post) {
		if (method == "/login" || method == "/register") {
			return method; 
		}
	}
	return normalize_path(request.path()); 
}
