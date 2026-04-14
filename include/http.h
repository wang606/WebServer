#ifndef HTTP_H
#define HTTP_H

#include "buffer.h"
#include "httprequest.h"
#include "httpresponse.h"
#include "logger.h"
#include "sqlconnpool.h"
#include "sqlconnraii.h"

class HttpConn {
public:
	enum class ReadResult {
		NeedMore, 
		ReadyToWrite, 
		Close, 
	}; 

	enum class WriteResult {
		NeedMore, 
		KeepAlive, 
		Close, 
	}; 

	HttpConn(int fd, std::string root_dir, SqlConnPool& sql_conn_pool, Logger& logger); 
	~HttpConn() = default; 

	HttpConn(const HttpConn&) = delete; 
	HttpConn& operator=(const HttpConn&) = delete; 

	ReadResult on_read(); 
	WriteResult on_write(); 
	void reset(); 

private:
	bool read_socket(); 
	ReadResult process_request(); 
	bool prepare_static_response(const std::string& request_path); 
	bool prepare_auth_response(); 
	static std::string normalize_path(const std::string& request_path); 
	static std::string route_for_request(const HttpRequest& request); 

	int fd_; 
	std::string root_dir_; 
	SqlConnPool& sql_conn_pool_; 
	Logger& logger_; 
	Buffer read_buffer_ { 8192 }; 
	HttpRequest request_; 
	HttpResponse response_; 
};

#endif // HTTP_H
