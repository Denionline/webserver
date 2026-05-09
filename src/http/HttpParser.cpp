#include "HttpParser.hpp"

static std::string trim(const std::string& s) {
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

static void to_lower(std::string& s) {
	std::transform(s.begin(), s.end(), s.begin(), ::tolower);
}

HttpParser::HttpParser():
	_stage(REQUEST_LINE),
	_contentLength(0),
	_chunked(false),
	_error(false)
{}

HttpParser::~HttpParser()
{}

bool	HttpParser::feed(const char* data, size_t len) {
	if (_error || _stage == DONE) {
		return (_stage == DONE);
	}

	_buffer.append(data, len);
	if (_stage == REQUEST_LINE) {
		size_t	pos = _buffer.find("\r\n");
		if (pos == std::string::npos) {
			return (false);
		}

		std::string	line = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 2);

		if (!_parseRequestLine(line))
			return (false);

		_stage = HEADERS;
	}

	if (_stage == HEADERS) {
		size_t	pos = _buffer.find("\r\n\r\n");
		if (pos == std::string::npos) {
			return (false);
		}

		std::string	raw_headers = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 4);

		if (!_parseHeaders(raw_headers)) {
			return (false);
		}

		if (_contentLength == 0 && !_chunked) {
			_stage = DONE;
			return (true);
		}

		_stage = BODY;
	}

	if (_stage == BODY) {
		if (_chunked) {
			while (true) {
				size_t	crlf = _buffer.find("\r\n");
				if (crlf == std::string::npos) {
					return (false);
				}

				std::string	size_line = _buffer.substr(0, crlf);
				size_t		chunk_size = std::strtoul(size_line.c_str(), NULL, 16);

				if (chunk_size == 0) {
					_stage = DONE;
					return (true);
				}

				if (_buffer.size() < crlf + 2 + chunk_size + 2) {
					return (false);
				}

				_request.body.append(_buffer, crlf + 2, chunk_size);
				_buffer.erase(0, crlf + 2 + chunk_size + 2);
			}
		}
		else {
			if (_buffer.size() < _contentLength) {
				return false;
			}

			_request.body = _buffer.substr(0, _contentLength);
			_buffer.erase(0, _contentLength);
			_stage = DONE;
			return (true);
		}
	}
	return (_stage == DONE);
}

const HttpRequest& HttpParser::getRequest() const {
	return (_request);
}

const HttpResponse& HttpParser::getResponse() const {
	return (_response);
}

void HttpParser::reset( void ) {
	_stage = REQUEST_LINE;
	_contentLength = 0;
	_chunked = false;
	_error = false;
	_errorMsg.clear();
	_request = HttpRequest();
	_response = HttpResponse();
}

bool HttpParser::isComplete() const {
	return (_stage == DONE);
}

bool HttpParser::hasError() const {
	return (_error);
}

const std::string& HttpParser::getError() const {
	return (_errorMsg);
}

bool HttpParser::_parseRequestLine(const std::string& line) {
	size_t first = line.find(' ');
	if (first == std::string::npos) {
		_error = true;
		_errorMsg = "Malformed request line: missing method";
		return (false);
	}

	size_t second = line.find(' ', first + 1);
	if (second == std::string::npos) {
		_error = true;
		_errorMsg = "Malformed request line: missing URI or version";
		return (false);
	}

	_request.method = line.substr(0, first);
	_request.uri = line.substr(first + 1, second - first - 1);
	_request.version = line.substr(second + 1);

	if (_request.method.empty() || _request.uri.empty() || _request.version.empty()) {
		_error = true;
		_errorMsg = "Malformed request line: empty token";
		return (false);
	}

	if (_request.version != "HTTP/1.0" && _request.version != "HTTP/1.1") {
		_error = true;
		_errorMsg = "Unsupported HTTP version: " + _request.version;
		return (false);
	}

	_splitUri();
	return (true);
}

bool HttpParser::_parseHeaders(const std::string& raw_headers) {
	size_t	start = 0, pos = 0;

	while (pos <= raw_headers.size()) {
		size_t		eol = raw_headers.find("\r\n", pos);
		std::string	line;

		if (eol == std::string::npos) {
			line = raw_headers.substr(start);
			pos = raw_headers.size() + 1;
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
			return false;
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
		return (false);
	}

	to_lower(key);
	_request.headers[key] = value;

	if (key == "content-length") {
		_contentLength = static_cast<size_t>(std::atoi(value.c_str()));
	}

	if (key == "transfer-encoding") {
		std::string enc = value;
		to_lower(enc);
		if (enc.find("chunked") != std::string::npos) {
			_chunked = true;
		}
	}
	return (true);
}

void HttpParser::_splitUri( void ) {
	size_t fragment = _request.uri.find('#');
	if (fragment != std::string::npos) {
		_request.uri.erase(fragment);
	}
}

bool HttpParser::_bodyComplete( void ) const {
	if (_chunked) {
		return _stage == DONE;
	}
	return (_request.body.size() >= _contentLength);
}

void	HttpParser::PathRootResolution( Socket s ) {
	const std::vector<LocationConfig>	locs = s.config.locations;
	LocationConfig						location;

	for (size_t i = 0; i < locs.size(); i++) {
		std::string		fileName = (locs[i].root + _request.uri);
		std::ifstream	file(fileName.c_str() + 1);

		// std::cout << fileName.c_str() + 1 << std::endl;
		if (file.is_open()) {
			std::string	result;
			while (getline(file, result)){
				_response.body += result;
			}
			std::cout << "Exits!!!!" << std::endl;
		}
	}
}

std::ostream&	operator<<( std::ostream& o , HttpResponse res ) {
	o
	<< "HttpResponse {" << std::endl
	<< "\tHeaders {" << std::endl;

	std::map<std::string, std::string>::iterator	it;
	for (it = res.headers.begin(); it != res.headers.end(); it++) {
		o << "\t\t" << (*it).first << ": " << (*it).second << std::endl;
	}
	o
	<< "\t}" << std::endl
	<< "\tBody: "
	<< res.body << std::endl
	<< "}";
	return (o);
}

std::ostream&	operator<<( std::ostream& o , HttpRequest req ) {
	o
	<< "HttpRequest {" << std::endl
	<< "\tURI: " << req.uri << std::endl
	<< "\tMethod: " << req.method << std::endl
	<< "\tVersion: " << req.version << std::endl
	<< "\tBody: " << req.body << std::endl
	<< "\tHeaders {" << req.body << std::endl;

	std::map<std::string, std::string>::iterator	it;
	for (it = req.headers.begin(); it != req.headers.end(); it++) {
		o << "\t\t" << (*it).first << ": " << (*it).second << std::endl;
	}
	std::cout << "\t}" << std::endl;
	std::cout << "}";
	return (o);
}
