#pragma once

#include <string>
#include <map>
#include <algorithm>
#include <cctype>

class HttpRequest {
	public:
		HttpRequest( void );
		~HttpRequest();

		void	setMethod(const std::string& method);
		void	setUri(const std::string& uri);
		void	setVersion(const std::string& version);
		void	setHeader(const std::string& key, const std::string& value);
		void	setBody(const std::string& body);
		void	appendBody(const std::string& chunk);

		const std::string&							getMethod() const;
		const std::string&							getUri() const;
		const std::string&							getVersion() const;
		const std::string&							getBody() const;
		const std::map<std::string, std::string>&	getHeaders() const;

		std::string	getHeader(const std::string& key) const;
		std::string	getPath()  const;
		std::string	getQuery() const;
		void		clear();

	private:
		std::string							_method;
		std::string							_uri;
		std::string							_version;
		std::map<std::string, std::string>	_headers;
		std::string							_body;
};
