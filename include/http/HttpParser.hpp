#pragma once

#include <string>
#include <iostream>
#include <sstream>
#include <fstream>
#include <map>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <climits>

#include "Socket.hpp"

struct	HttpRequest {
	std::string							method;
	std::string							uri;
	std::string							version;
	std::map<std::string, std::string>	headers;
	std::string							body;
};

struct HttpResponse {
	// --- Status ---
	int         status_code;    // 200, 404, 403, 500 ...
	std::string reason_phrase;  // "OK", "Not Found", "Forbidden" ...

	// --- Headers ---
	std::map<std::string, std::string> headers;
	// Common headers you'll set:
	//   "Content-Type"   -> "text/html"
	//   "Content-Length" -> "1024"
	//   "Connection"     -> "keep-alive" or "close"
	//   "Location"       -> "/new/path"  (for 301/302 redirects)

	// --- Body ---
	std::string body;           // raw response body (HTML, file bytes, etc.)

	// --- Constructor: sensible defaults ---
	HttpResponse():
		status_code(200),
		reason_phrase("OK")
	{
		headers["Content-Type"] = "text/html";
		headers["Connection"]   = "keep-alive";
	}
};

class HttpParser {
	private:
		bool	_parseRequestLine( const std::string& );
		bool	_parseHeaders( const std::string& );
		bool	_parseHeader( const std::string& );

		void	_splitUri( void );

		bool	_bodyComplete() const;

		enum Stage { REQUEST_LINE, HEADERS, BODY, DONE };

		Stage			_stage;
		std::string		_buffer;
		size_t			_contentLength;
		bool			_chunked;
		bool			_error;
		std::string		_errorMsg;

		ServerConfig	_config;

		HttpRequest		_request;
		HttpResponse	_response;

	public:
		bool					feed( const char* , size_t );
		const HttpRequest&		getRequest( void ) const;
		const HttpResponse&		getResponse( void ) const;
		void					reset( void );
		bool					isComplete( void ) const;
		bool					hasError( void ) const;
		const std::string&		getError( void ) const;

		void	PathRootResolution( Socket );

		HttpParser();
		~HttpParser();
};

std::ostream&	operator<<( std::ostream& , HttpResponse );
std::ostream&	operator<<( std::ostream& , HttpRequest );
