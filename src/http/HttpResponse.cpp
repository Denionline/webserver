#include "HttpResponse.hpp"

HttpResponse::HttpResponse( void ):
	_statusCode(200),
	_reasonPhrase("OK")
{
	_headers["Content-Type"] = "text/html";
	_headers["Connection"] = "keep-alive";
}

HttpResponse::~HttpResponse()
{}

void	HttpResponse::setStatus(int code, const std::string& reason) {
	_statusCode = code;
	_reasonPhrase = reason;
}

void	HttpResponse::setHeader(const std::string& key, const std::string& value) {
	_headers[key] = value;
}

void	HttpResponse::setBody(const std::string& body) {
	_body = body;

	std::ostringstream	ss;
	ss << _body.size();
	_headers["Content-Length"] = ss.str();
}

void	HttpResponse::setBody( const std::string& body, const std::string& content_type ) {
	_headers["Content-Type"] = content_type;
	setBody(body);
}

int	HttpResponse::getStatusCode( void ) const {
	return (_statusCode);
}

const std::string&	HttpResponse::getReasonPhrase( void ) const {
	return (_reasonPhrase);
}

const std::string& HttpResponse::getBody( void ) const {
	return (_body);
}

const std::map<std::string, std::string>&	HttpResponse::getHeaders( void ) const {
	return (_headers);
}

std::string HttpResponse::getHeader( const std::string& key ) const {
	std::map<std::string, std::string>::const_iterator	it = _headers.find(key);
	if (it == _headers.end()) {
		return ("");
	}
	return (it->second);
}

std::string	HttpResponse::serialize() const {
	std::ostringstream	raw;

	raw << "HTTP/1.1 " << _statusCode << " " << _reasonPhrase << "\r\n";

	std::map<std::string, std::string>::const_iterator	it;
	for (it = _headers.begin(); it != _headers.end(); ++it) {
		raw << it->first << ": " << it->second << "\r\n";
	}

	raw << "\r\n" << _body;

	return (raw.str());
}

void HttpResponse::clear() {
	_statusCode = 200;
	_reasonPhrase = "OK";
	_headers.clear();
	_body.clear();
	_headers["Content-Type"] = "text/html";
	_headers["Connection"] = "keep-alive";
}
