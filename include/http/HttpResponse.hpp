#pragma once

#include "HttpRequest.hpp"

#include <string>
#include <sstream>
#include <map>

class HttpResponse {
	public:
		HttpResponse( void );
		~HttpResponse();

		void	setStatus( int , const std::string& );
		void	setHeader( const std::string& , const std::string& );
		void	setBody( const std::string& );
		void	setBody( const std::string& , const std::string& );

		int											getStatusCode( void ) const;
		const std::string&							getReasonPhrase( void ) const;
		const std::string&							getBody( void ) const;
		const std::map<std::string, std::string>&	getHeaders( void ) const;
		std::string									getHeader( const std::string& ) const;

		std::string	serialize() const;
		void		clear();

	private:
		int									_statusCode;
		std::string							_reasonPhrase;
		std::map<std::string, std::string>	_headers;
		std::string							_body;
};
