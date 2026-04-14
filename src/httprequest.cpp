#include "httprequest.h"

void HttpRequest::reset() {
	method_ = Method::Invalid; 
	state_ = State::RequestLine; 
	path_.clear(); 
	version_.clear(); 
	body_.clear(); 
	keep_alive_ = false; 
	content_length_ = 0; 
	scan_pos_ = 0; 
	body_start_pos_ = 0; 
	headers_.clear(); 
	params_.clear(); 
}

std::string HttpRequest::trim(const std::string& text) {
	const auto first = text.find_first_not_of(" \t\r\n"); 
	if (first == std::string::npos) {
		return ""; 
	}
	const auto last = text.find_last_not_of(" \t\r\n"); 
	return text.substr(first, last - first + 1); 
}

std::string HttpRequest::lower(const std::string& text) {
    std::string lower = text; 
	std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) {
		return static_cast<char>(std::tolower(ch)); 
	}); 
	return lower; 
}

std::string HttpRequest::url_decode(const std::string& text) {
	std::string decoded; 
	decoded.reserve(text.size()); 
	for (size_t i = 0; i < text.size(); ++i) {
		const char ch = text[i]; 
		if (ch == '+') {
			decoded.push_back(' '); 
		} else if (ch == '%' && i + 2 < text.size()) {
			const std::string hex = text.substr(i + 1, 2); 
			char* end = nullptr; 
			const long value = std::strtol(hex.c_str(), &end, 16); 
			if (end && *end == '\0') {
				decoded.push_back(static_cast<char>(value)); 
				i += 2; 
			} else {
				decoded.push_back(ch); 
			}
		} else {
			decoded.push_back(ch); 
		}
	}
	return decoded; 
}

void HttpRequest::parse_query_string(const std::string& query, std::unordered_map<std::string, std::string>& params) {
	size_t start = 0; 
	while (start < query.size()) {
		const size_t amp = query.find('&', start); 
		const std::string part = query.substr(start, amp == std::string::npos ? std::string::npos : amp - start); 
		const size_t eq = part.find('='); 
		const std::string key = url_decode(trim(eq == std::string::npos ? part : part.substr(0, eq))); 
		const std::string value = url_decode(trim(eq == std::string::npos ? "" : part.substr(eq + 1))); 
		if (!key.empty()) params[key] = value; 
		if (amp == std::string::npos) break; 
		start = amp + 1; 
	}
}

std::string HttpRequest::param(const std::string& key) const {
	const auto it = params_.find(key); 
    return (it != params_.end()) ? it->second : ""; 
}

HttpRequest::ParseStatus HttpRequest::parse(const char* data, size_t len, size_t& consumed, std::string& error) {
	consumed = 0; 
	error.clear(); 

	if (state_ == State::Finish) {
		consumed = body_start_pos_ + content_length_; 
		return ParseStatus::Complete; 
	}

	auto find_crlf = [data, len](size_t from) -> size_t {
		for (size_t i = from; i + 1 < len; ++i) {
			if (data[i] == '\r' && data[i + 1] == '\n') {
				return i; 
			}
		}
		return std::string::npos; 
	}; 

	while (state_ == State::RequestLine || state_ == State::Headers) {
		const size_t line_end = find_crlf(scan_pos_); 
		if (line_end == std::string::npos) {
			return ParseStatus::Incomplete; 
		}

		const std::string line(data + scan_pos_, line_end - scan_pos_); 
		scan_pos_ = line_end + 2; 

		if (state_ == State::RequestLine) {
			if (line.empty()) {
				error = "empty request line"; 
				return ParseStatus::Error; 
			}

			std::istringstream request_line_stream(line); 
			std::string method_text; 
			std::string full_path; 
			if (!(request_line_stream >> method_text >> full_path >> version_)) {
				error = "invalid request line"; 
				return ParseStatus::Error; 
			}

			method_text = lower(method_text); 
			if (method_text == "get") {
				method_ = Method::Get; 
			} else if (method_text == "post") {
				method_ = Method::Post; 
			} else {
				error = "unsupported method"; 
				return ParseStatus::Error; 
			}

			const size_t query_pos = full_path.find('?'); 
			if (query_pos == std::string::npos) {
				path_ = full_path; 
			} else {
				path_ = full_path.substr(0, query_pos); 
				parse_query_string(full_path.substr(query_pos + 1), params_); 
			}

			state_ = State::Headers; 
			continue; 
		}

		if (line.empty()) {
			if (const auto it = headers_.find("connection"); it != headers_.end()) {
				keep_alive_ = lower(it->second).find("keep-alive") != std::string::npos; 
			} else {
				keep_alive_ = version_ == "HTTP/1.1"; 
			}

			body_start_pos_ = scan_pos_; 
			if (content_length_ == 0) {
				state_ = State::Finish; 
				consumed = body_start_pos_; 
				return ParseStatus::Complete; 
			}

			state_ = State::Body; 
			break; 
		}

		const size_t colon = line.find(':'); 
		if (colon == std::string::npos) {
			continue; 
		}

		const std::string key = lower(trim(line.substr(0, colon))); 
		const std::string value = trim(line.substr(colon + 1)); 
		headers_[key] = value; 
		if (key == "content-length") {
			try {
				content_length_ = static_cast<size_t>(std::stoul(value)); 
			} catch (...) {
				error = "invalid content-length"; 
				return ParseStatus::Error; 
			}
		}
	}

	if (state_ == State::Body) {
		if (len < body_start_pos_ + content_length_) {
			return ParseStatus::Incomplete; 
		}

		body_.assign(data + body_start_pos_, content_length_); 
		if (method_ == Method::Post && !body_.empty()) {
			parse_query_string(body_, params_); 
		}
		state_ = State::Finish; 
		consumed = body_start_pos_ + content_length_; 
		return ParseStatus::Complete; 
	}

	return ParseStatus::Incomplete; 
}
