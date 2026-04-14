#ifndef HTTPREQUEST_H
#define HTTPREQUEST_H

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>
#include <unordered_map>

class HttpRequest {
public:
	enum class Method {
		Invalid, 
		Get, 
		Post, 
	}; 

	enum class ParseStatus {
		Complete, 
		Incomplete, 
		Error, 
	}; 

	enum class State {
		RequestLine, 
		Headers, 
		Body, 
		Finish, 
	}; 

	HttpRequest() = default; 
	~HttpRequest() = default; 

	void reset(); 
	ParseStatus parse(const char* data, size_t len, size_t& consumed, std::string& error); 

	Method method() const { return method_; }
	const std::string& path() const { return path_; }
	const std::string& version() const { return version_; }
	const std::string& body() const { return body_; }
	bool keep_alive() const { return keep_alive_; }
	size_t content_length() const { return content_length_; }
	const std::unordered_map<std::string, std::string>& headers() const { return headers_; }
	const std::unordered_map<std::string, std::string>& params() const { return params_; }
	std::string param(const std::string& key) const; 

private:
	static std::string trim(const std::string& text); 
	static std::string lower(const std::string& text); 
	static std::string url_decode(const std::string& text); 
	static void parse_query_string(const std::string& query, std::unordered_map<std::string, std::string>& params); 

	Method method_ { Method::Invalid }; 
	State state_ { State::RequestLine }; 
	std::string path_; 
	std::string version_; 
	std::string body_; 
	bool keep_alive_ { false }; 
	size_t content_length_ { 0 }; 
	size_t scan_pos_ { 0 }; 
	size_t body_start_pos_ { 0 }; 
	std::unordered_map<std::string, std::string> headers_; 
	std::unordered_map<std::string, std::string> params_; 
}; 

#endif // HTTPREQUEST_H
