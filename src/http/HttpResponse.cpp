#include "HttpResponse.hpp"
#include <sstream>

// ─────────────────────────────────────────────
//  Lifecycle
// ─────────────────────────────────────────────

HttpResponse::HttpResponse()
	: _statusCode(200)
	, _reasonPhrase("OK")
{
	_headers["Content-Type"] = "text/html";
	_headers["Connection"]   = "keep-alive";
}

HttpResponse::~HttpResponse() {}

// ─────────────────────────────────────────────
//  Setters
// ─────────────────────────────────────────────

void HttpResponse::setStatus(int code, const std::string& reason)
{
	_statusCode   = code;
	_reasonPhrase = reason;
}

void HttpResponse::setHeader(const std::string& key, const std::string& value)
{
	_headers[key] = value;
}

void HttpResponse::setBody(const std::string& body)
{
	_body = body;

	// Always keep Content-Length in sync with the actual body size
	std::ostringstream ss;
	ss << _body.size();
	_headers["Content-Length"] = ss.str();
}

void HttpResponse::setBody(const std::string& body, const std::string& content_type)
{
	_headers["Content-Type"] = content_type;
	setBody(body);  // delegates to the single-arg version to set Content-Length
}

// ─────────────────────────────────────────────
//  Getters
// ─────────────────────────────────────────────

int HttpResponse::getStatusCode() const
{
	return _statusCode;
}

const std::string& HttpResponse::getReasonPhrase() const
{
	return _reasonPhrase;
}

const std::string& HttpResponse::getBody() const
{
	return _body;
}

const std::map<std::string, std::string>& HttpResponse::getHeaders() const
{
	return _headers;
}

std::string HttpResponse::getHeader(const std::string& key) const
{
	std::map<std::string, std::string>::const_iterator it = _headers.find(key);
	if (it == _headers.end())
		return "";
	return it->second;
}

// ─────────────────────────────────────────────
//  Serializer
// ─────────────────────────────────────────────

std::string HttpResponse::serialize() const
{
	std::ostringstream raw;

	// Status line
	raw << "HTTP/1.1 " << _statusCode << " " << _reasonPhrase << "\r\n";

	// Headers
	std::map<std::string, std::string>::const_iterator it;
	for (it = _headers.begin(); it != _headers.end(); ++it)
		raw << it->first << ": " << it->second << "\r\n";

	// Blank line separating headers from body
	raw << "\r\n";

	// Body
	raw << _body;

	return raw.str();
}

void HttpResponse::clear()
{
	_statusCode   = 200;
	_reasonPhrase = "OK";
	_headers.clear();
	_body.clear();
	_headers["Content-Type"] = "text/html";
	_headers["Connection"]   = "keep-alive";
}
