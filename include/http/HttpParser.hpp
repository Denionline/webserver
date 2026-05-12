#pragma once

#include "HttpResponse.hpp"

#include <string>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <climits>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <cstdlib>
#include <climits>

class HttpParser {
	public:
		HttpParser();
		~HttpParser();

		bool				feed(const char* data, size_t len);
		const HttpRequest&	getRequest() const;
		void				reset();
		bool				isComplete() const;
		bool				hasError() const;
		const std::string&	getError() const;
		HttpResponse		build_response( const HttpRequest& );

	private:
		bool	_parseRequestLine(const std::string& line);
		bool	_parseHeaders(const std::string& raw_headers);
		bool	_parseHeader(const std::string& line);
		void	_splitUri();
		bool	_bodyComplete() const;

		enum	Stage { REQUEST_LINE, HEADERS, BODY, DONE };

		Stage		_stage;
		std::string	_buffer;
		HttpRequest	_request;
		size_t		_contentLength;
		bool		_chunked;
		bool		_error;
		std::string	_errorMsg;
};
