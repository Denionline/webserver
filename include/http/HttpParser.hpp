#pragma once

#include <string>
#include <iostream>
#include <sstream>
#include <map>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <climits>

struct	HttpRequest {
	std::string							method;
	std::string							uri;
	std::string							version;
	std::map<std::string, std::string>	headers;
	std::string							body;
};

class HttpParser {
	private:
		bool	_parseRequestLine( const std::string& );
		bool	_parseHeaders( const std::string& );
		bool	_parseHeader( const std::string& );

		void	_splitUri( void );

		bool	_bodyComplete() const;

		enum Stage { REQUEST_LINE, HEADERS, BODY, DONE };

		Stage		_stage;
		std::string	_buffer;
		HttpRequest	_request;
		size_t		_contentLength;
		bool		_chunked;
		bool		_error;
		std::string	_errorMsg;

	public:
		bool					feed( const char* , size_t );
		const HttpRequest&		getRequest( void ) const;
		void					reset( void );
		bool					isComplete( void ) const;
		bool					hasError( void ) const;
		const std::string&		getError( void ) const;

		HttpParser();
		~HttpParser();
};
