#include "HttpParser.hpp"
#include <iostream>

static std::string	trim(const std::string& s) {
	size_t	start = 0, end;
	while (start < s.size() && std::isspace((unsigned char)s[start])) {
		++start;
	}

	end = s.size();
	while (end > start && std::isspace((unsigned char)s[end - 1])) {
		--end;
	}
	return (s.substr(start, end - start));
}

static std::string	to_lower_copy(const std::string& s) {
	std::string	result(s);
	std::transform(result.begin(), result.end(), result.begin(), ::tolower);
	return (result);
}

HttpParser::HttpParser():
	_stage(REQUEST_LINE),
	_contentLength(0),
	_chunked(false),
	_error(false)
{}

HttpParser::~HttpParser() {}

bool	HttpParser::feed(const char* data, size_t len)
{
	if (_error) {
		return (false);
	}
	if (_stage == DONE) {
		return (true);
	}

	_buffer.append(data, len);

	if (_stage == REQUEST_LINE) {
		while (true)
		{
			size_t pos = _buffer.find("\r\n");
			if (pos == std::string::npos)
				return (true);

			std::string line = _buffer.substr(0, pos);
			_buffer.erase(0, pos + 2);
			if (line.empty())
				continue;
			if (!_parseRequestLine(line))
				return (false);
			break;
		}
		_stage = HEADERS;
	}

	if (_stage == HEADERS) {
		size_t pos = _buffer.find("\r\n\r\n");
		if (pos == std::string::npos) {
			return (true);
		}

		std::string raw_headers = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 4);

		if (!_parseHeaders(raw_headers)) {
			return (false);
		}

		if (_contentLength == 0 && !_chunked) {
			_stage = DONE;
			return (true);
		}
		if (!_chunked)
			_buffer.reserve(_contentLength);
		_stage = BODY;
	}

	if (_stage == BODY) {
		if (_chunked) {
			while (true) {
				size_t	crlf = _buffer.find("\r\n");
				if (crlf == std::string::npos) {
					return true;
				}

				size_t	chunk_size = std::strtoul(_buffer.substr(0, crlf).c_str(), NULL, 16);
				if (chunk_size == 0) {
					_buffer.erase(0, crlf + 4);
					_stage = DONE;
					return (true);
				}

				if (_buffer.size() < crlf + 2 + chunk_size + 2) {
					break;
				}

				_request.appendBody(_buffer.substr(crlf + 2, chunk_size));
				_buffer.erase(0, crlf + 2 + chunk_size + 2);
			}
		}
		else {
			if (_buffer.size() < _contentLength) {
				return (true);
			}

			_request.setBody(_buffer.substr(0, _contentLength));
			_buffer.erase(0, _contentLength);
			_stage = DONE;
		}
	}
	return (!_error);
}

const	HttpRequest& HttpParser::getRequest() const {
	return (_request);
}

void	HttpParser::reset() {
	_buffer.clear();
	_contentLength = 0;
	_chunked = false;
	_error = false;
	_stage = REQUEST_LINE;

	_errorMsg.clear();
	_request.clear();
}

bool	HttpParser::isComplete() const {
	return (_stage == DONE);
}

bool	HttpParser::hasError() const {
	return (_error);
}

const	std::string& HttpParser::getError() const {
	return (_errorMsg);
}

bool	HttpParser::_parseRequestLine( const std::string& line ) {
	size_t first = line.find(' ');
	if (first == std::string::npos)
	{
		_error    = true;
		_errorMsg = "Malformed request line: missing method";
		std::cerr << "[PARSER] fd=N/A raw line=[" << line << "]" << std::endl;
		return false;
	}

	size_t second = line.find(' ', first + 1);
	if (second == std::string::npos)
	{
		_error    = true;
		_errorMsg = "Malformed request line: missing URI or version";
		return false;
	}

	std::string method  = line.substr(0, first);
	std::string uri     = line.substr(first + 1, second - first - 1);
	std::string version = line.substr(second + 1);

	if (method.empty() || uri.empty() || version.empty())
	{
		_error    = true;
		_errorMsg = "Malformed request line: empty token";
		return false;
	}

	if (version != "HTTP/1.0" && version != "HTTP/1.1")
	{
		_error    = true;
		_errorMsg = "Unsupported HTTP version: " + version;
		return false;
	}

	_request.setMethod(method);
	_request.setUri(uri);
	_request.setVersion(version);

	_splitUri();
	return true;
}

bool HttpParser::_parseHeaders(const std::string& raw_headers) {
	size_t	start = 0, pos = 0;

	while (pos <= raw_headers.size()) {
		size_t		eol = raw_headers.find("\r\n", pos);
		std::string	line;

		if (eol == std::string::npos) {
			line = raw_headers.substr(start);
			pos  = raw_headers.size() + 1;
		}
		else {
			line = raw_headers.substr(start, eol - start);
			pos = eol + 2;
			start = pos;
		}

		if (line.empty()) {
			continue;
		}

		if (!_parseHeader(line)) {
			return (false);
		}
	}
	return (true);
}

bool HttpParser::_parseHeader(const std::string& line) {
	size_t	colon = line.find(':');

	if (colon == std::string::npos) {
		_error = true;
		_errorMsg = "Malformed header: " + line;
		return (false);
	}

	std::string	key = trim(line.substr(0, colon));
	std::string	value = trim(line.substr(colon + 1));

	if (key.empty()) {
		_error = true;
		_errorMsg = "Empty header name";
		return false;
	}

	_request.setHeader(key, value);

	std::string	lower_key = to_lower_copy(key);

	if (lower_key == "content-length") {
		_contentLength = static_cast<size_t>(std::strtoul(value.c_str(), NULL, 10));
	}

	if (lower_key == "transfer-encoding" && to_lower_copy(value).find("chunked") != std::string::npos) {
		_chunked = true;
	}
	return (true);
}

void	HttpParser::_splitUri() {
	std::string	uri = _request.getUri();

	size_t	fragment = uri.find('#');
	if (fragment != std::string::npos) {
		uri.erase(fragment);
	}
	_request.setUri(uri);
}

bool	HttpParser::_bodyComplete() const {
	if (_chunked) {
		return (_stage == DONE);
	}
	return (_request.getBody().size() >= _contentLength);
}
