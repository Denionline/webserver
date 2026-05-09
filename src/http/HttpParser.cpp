#include "HttpParser.hpp"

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
	if (_error || _stage == DONE) {
		return _stage == DONE;
	}

	_buffer.append(data, len);

	if (_stage == REQUEST_LINE) {
		size_t pos = _buffer.find("\r\n");
		if (pos == std::string::npos) {
			return (false);
		}

		std::string line = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 2);
		if (!_parseRequestLine(line)) {
			return (false);
		}
		_stage = HEADERS;
	}

	if (_stage == HEADERS) {
		size_t pos = _buffer.find("\r\n\r\n");
		if (pos == std::string::npos) {
			return (false);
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
		_stage = BODY;
	}

	if (_stage == BODY) {
		if (_chunked) {
			while (true) {
				size_t	crlf = _buffer.find("\r\n");
				if (crlf == std::string::npos) {
					return false;
				}

				size_t	chunk_size = std::strtoul(_buffer.substr(0, crlf).c_str(), NULL, 16);
				if (chunk_size == 0) {
					_stage = DONE;
					return (true);
				}

				if (_buffer.size() < crlf + 2 + chunk_size + 2) {
					return (false);
				}

				_request.appendBody(_buffer.substr(crlf + 2, chunk_size));
				_buffer.erase(0, crlf + 2 + chunk_size + 2);
			}
		}
		else {
			if (_buffer.size() < _contentLength) {
				return false;
			}

			_request.setBody(_buffer.substr(0, _contentLength));
			_buffer.erase(0, _contentLength);
			_stage = DONE;
			return (true);
		}
	}
	return (_stage == DONE);
}

const	HttpRequest& HttpParser::getRequest() const {
	return (_request);
}

void	HttpParser::reset() {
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

static std::string get_mime(const std::string& path) {
		const struct { const char* ext; const char* mime; } mime_table[] = {
		{ ".html", "text/html" },
		{ ".css", "text/css" },
		{ ".js",  "application/javascript" },
		{ ".json", "application/json" },
		{ ".png", "image/png" },
		{ ".jpg", "image/jpeg" },
		{ ".jpeg", "image/jpeg" },
		{ ".gif", "image/gif" },
		{ ".svg", "image/svg+xml" },
		{ ".ico", "image/x-icon" },
		{ ".txt", "text/plain" },
		{ ".pdf", "application/pdf" },
		{ NULL , NULL}
	};

	size_t	dot = path.rfind('.');
	if (dot == std::string::npos) {
		return "application/octet-stream";
	}

	std::string	ext = path.substr(dot);
	for (int i = 0; mime_table[i].ext != NULL; i++) {
		if (ext == mime_table[i].ext) {
			return (mime_table[i].mime);
		}
	}

	return ("application/octet-stream");
}

static std::string resolve_path(const std::string& uri) {
	const std::string	root_dir("./www");

	std::string	path = uri;
	size_t		q = path.find('?');
	if (q != std::string::npos) {
		path = path.substr(0, q);
	}

	std::string	joined = root_dir + path;

	char	resolved[PATH_MAX];
	if (realpath(joined.c_str(), resolved) == NULL) {
		return ("");
	}

	char	resolved_root[PATH_MAX];
	if (realpath(root_dir.c_str(), resolved_root) == NULL) {
		return ("");
	}

	return (std::string(resolved));
}

static HttpResponse	serve_file( const std::string& filepath ) {
	std::ifstream	file(filepath.c_str(), std::ios::binary);

	if (!file.is_open()) {
		HttpResponse	res;

		res.setStatus(500, "Internal Server Error");
		res.setBody(
			"<html><body><h1>500 Internal Server Error</h1></body></html>",
			"text/html"
		);
		return res;
	}

	std::ostringstream	ss;
	ss << file.rdbuf();

	HttpResponse	res;
	res.setStatus(200, "OK");
	res.setBody(ss.str(), get_mime(filepath));
	return (res);
}

static HttpResponse _makeError(int code, const std::string& reason) {
	HttpResponse	res;
	res.setStatus(code, reason);

	std::ostringstream	body;

	body
	<< "<html><body><h1>"
	<< code
	<< " "
	<< reason
	<< "</h1></body></html>";

	res.setBody(body.str(), "text/html");
	return (res);
}

HttpResponse	HttpParser::build_response( const HttpRequest& req ) {
	// ── GET ───────────────────────────────────
	if (req.getMethod() == "GET")
	{
		std::string path = resolve_path(req.getPath());

		if (path.empty())
			return _makeError(403, "Forbidden");

		struct stat st;

		// Directory → try index.html inside it
		if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
		{
			std::string index = path + "/index.html";
			if (stat(index.c_str(), &st) == 0)
				path = index;
			else
				return _makeError(403, "Forbidden");
		}

		if (stat(path.c_str(), &st) != 0)
			return _makeError(404, "Not Found");

		return serve_file(path);
	}

	// ── POST ──────────────────────────────────
	if (req.getMethod() == "POST")
	{
		// Placeholder — wire in your CGI / upload handler here
		(void)req;
		return _makeError(501, "Not Implemented");
	}

	// ── DELETE ────────────────────────────────
	if (req.getMethod() == "DELETE")
	{
		std::string path = resolve_path(req.getPath());

		if (path.empty())
			return _makeError(403, "Forbidden");

		if (std::remove(path.c_str()) != 0)
			return _makeError(404, "Not Found");

		HttpResponse res;
		res.setStatus(204, "No Content");
		return res;
	}

	// ── Unknown method ────────────────────────
	HttpResponse res = _makeError(405, "Method Not Allowed");
	res.setHeader("Allow", "GET, POST, DELETE");
	return res;
}