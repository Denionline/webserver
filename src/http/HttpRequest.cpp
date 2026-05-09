#include "HttpRequest.hpp"

// ─────────────────────────────────────────────
//  Lifecycle
// ─────────────────────────────────────────────

HttpRequest::HttpRequest() {}

HttpRequest::~HttpRequest() {}

// ─────────────────────────────────────────────
//  Setters
// ─────────────────────────────────────────────

void HttpRequest::setMethod(const std::string& method)
{
	_method = method;
}

void HttpRequest::setUri(const std::string& uri)
{
	_uri = uri;
}

void HttpRequest::setVersion(const std::string& version)
{
	_version = version;
}

void HttpRequest::setHeader(const std::string& key, const std::string& value)
{
	// Normalize key to lowercase for case-insensitive lookup
	std::string lower_key = key;
	std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
	_headers[lower_key] = value;
}

void HttpRequest::setBody(const std::string& body)
{
	_body = body;
}

void HttpRequest::appendBody(const std::string& chunk)
{
	_body += chunk;
}

// ─────────────────────────────────────────────
//  Getters
// ─────────────────────────────────────────────

const std::string& HttpRequest::getMethod() const
{
	return _method;
}

const std::string& HttpRequest::getUri() const
{
	return _uri;
}

const std::string& HttpRequest::getVersion() const
{
	return _version;
}

const std::string& HttpRequest::getBody() const
{
	return _body;
}

const std::map<std::string, std::string>& HttpRequest::getHeaders() const
{
	return _headers;
}

std::string HttpRequest::getHeader(const std::string& key) const
{
	std::string lower_key = key;
	std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);

	std::map<std::string, std::string>::const_iterator it = _headers.find(lower_key);
	if (it == _headers.end())
		return "";
	return it->second;
}

std::string HttpRequest::getPath() const
{
	size_t q = _uri.find('?');
	if (q == std::string::npos)
		return _uri;
	return _uri.substr(0, q);
}

std::string HttpRequest::getQuery() const
{
	size_t q = _uri.find('?');
	if (q == std::string::npos)
		return "";
	return _uri.substr(q + 1);
}

// ─────────────────────────────────────────────
//  Reset
// ─────────────────────────────────────────────

void HttpRequest::clear()
{
	_method.clear();
	_uri.clear();
	_version.clear();
	_headers.clear();
	_body.clear();
}
