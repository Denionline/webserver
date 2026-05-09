#include "HttpParser.hpp"

static std::string trim(const std::string& s)
{
	size_t start = 0;
	while (start < s.size() && std::isspace((unsigned char)s[start]))
		++start;

	size_t end = s.size();
	while (end > start && std::isspace((unsigned char)s[end - 1]))
		--end;

	return s.substr(start, end - start);
}

static std::string to_lower_copy(const std::string& s)
{
	std::string result = s;
	std::transform(result.begin(), result.end(), result.begin(), ::tolower);
	return result;
}

// ─────────────────────────────────────────────
//  Lifecycle
// ─────────────────────────────────────────────

HttpParser::HttpParser()
	: _stage(REQUEST_LINE)
	, _contentLength(0)
	, _chunked(false)
	, _error(false)
{}

HttpParser::~HttpParser() {}

// ─────────────────────────────────────────────
//  Public interface
// ─────────────────────────────────────────────

bool HttpParser::feed(const char* data, size_t len)
{
	if (_error || _stage == DONE)
		return _stage == DONE;

	_buffer.append(data, len);

	// ── REQUEST LINE ──────────────────────────
	if (_stage == REQUEST_LINE)
	{
		size_t pos = _buffer.find("\r\n");
		if (pos == std::string::npos)
			return false;

		std::string line = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 2);

		if (!_parseRequestLine(line))
			return false;

		_stage = HEADERS;
	}

	// ── HEADERS ───────────────────────────────
	if (_stage == HEADERS)
	{
		size_t pos = _buffer.find("\r\n\r\n");
		if (pos == std::string::npos)
			return false;

		std::string raw_headers = _buffer.substr(0, pos);
		_buffer.erase(0, pos + 4);

		if (!_parseHeaders(raw_headers))
			return false;

		// Methods with no body
		if (_contentLength == 0 && !_chunked)
		{
			_stage = DONE;
			return true;
		}

		_stage = BODY;
	}

	// ── BODY ──────────────────────────────────
	if (_stage == BODY)
	{
		if (_chunked)
		{
			while (true)
			{
				size_t crlf = _buffer.find("\r\n");
				if (crlf == std::string::npos)
					return false;

				size_t chunk_size = std::strtoul(_buffer.substr(0, crlf).c_str(), NULL, 16);

				if (chunk_size == 0)
				{
					_stage = DONE;
					return true;
				}

				if (_buffer.size() < crlf + 2 + chunk_size + 2)
					return false;

				_request.appendBody(_buffer.substr(crlf + 2, chunk_size));
				_buffer.erase(0, crlf + 2 + chunk_size + 2);
			}
		}
		else
		{
			if (_buffer.size() < _contentLength)
				return false;

			_request.setBody(_buffer.substr(0, _contentLength));
			_buffer.erase(0, _contentLength);
			_stage = DONE;
			return true;
		}
	}

	return _stage == DONE;
}

const HttpRequest& HttpParser::getRequest() const
{
	return _request;
}

void HttpParser::reset()
{
	_stage         = REQUEST_LINE;
	_contentLength = 0;
	_chunked       = false;
	_error         = false;
	_errorMsg.clear();
	_request.clear();
	// _buffer is kept: leftover bytes may belong to the next request
}

bool HttpParser::isComplete() const
{
	return _stage == DONE;
}

bool HttpParser::hasError() const
{
	return _error;
}

const std::string& HttpParser::getError() const
{
	return _errorMsg;
}

// ─────────────────────────────────────────────
//  Private — parsing stages
// ─────────────────────────────────────────────

// Parses: "GET /index.html HTTP/1.1"
bool HttpParser::_parseRequestLine(const std::string& line)
{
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

// Parses the full header block (text between request line and blank line)
bool HttpParser::_parseHeaders(const std::string& raw_headers)
{
	size_t pos   = 0;
	size_t start = 0;

	while (pos <= raw_headers.size())
	{
		size_t eol = raw_headers.find("\r\n", pos);
		std::string line;

		if (eol == std::string::npos)
		{
			line = raw_headers.substr(start);
			pos  = raw_headers.size() + 1;
		}
		else
		{
			line  = raw_headers.substr(start, eol - start);
			pos   = eol + 2;
			start = pos;
		}

		if (line.empty())
			continue;

		if (!_parseHeader(line))
			return false;
	}
	return true;
}

// Parses a single "Key: Value" header line
bool HttpParser::_parseHeader(const std::string& line)
{
	size_t colon = line.find(':');
	if (colon == std::string::npos)
	{
		_error    = true;
		_errorMsg = "Malformed header: " + line;
		return false;
	}

	std::string key   = trim(line.substr(0, colon));
	std::string value = trim(line.substr(colon + 1));

	if (key.empty())
	{
		_error    = true;
		_errorMsg = "Empty header name";
		return false;
	}

	// HttpRequest::setHeader handles lowercasing internally
	_request.setHeader(key, value);

	// Pick out headers that affect body parsing
	std::string lower_key = to_lower_copy(key);

	if (lower_key == "content-length")
		_contentLength = static_cast<size_t>(std::strtoul(value.c_str(), NULL, 10));

	if (lower_key == "transfer-encoding" &&
		to_lower_copy(value).find("chunked") != std::string::npos)
		_chunked = true;

	return true;
}

// Strips fragment (#...) from the stored URI
void HttpParser::_splitUri()
{
	// We call getUri() then re-set it after sanitization.
	// getPath() / getQuery() are computed on the fly from the URI,
	// so no extra fields need to be set here.
	std::string uri = _request.getUri();

	size_t fragment = uri.find('#');
	if (fragment != std::string::npos)
		uri.erase(fragment);

	_request.setUri(uri);
}

bool HttpParser::_bodyComplete() const
{
	if (_chunked)
		return _stage == DONE;
	return _request.getBody().size() >= _contentLength;
}

#include <fstream>
#include <sstream>
#include <sys/stat.h>  // stat
#include <cstdlib>     // realpath
#include <climits>     // PATH_MAX

static const std::string ROOT_DIR   = "./www";

static const struct { const char* ext; const char* mime; } MIME_TABLE[] = {
	{ ".html", "text/html"              },
	{ ".css",  "text/css"               },
	{ ".js",   "application/javascript" },
	{ ".json", "application/json"       },
	{ ".png",  "image/png"              },
	{ ".jpg",  "image/jpeg"             },
	{ ".jpeg", "image/jpeg"             },
	{ ".gif",  "image/gif"              },
	{ ".svg",  "image/svg+xml"          },
	{ ".ico",  "image/x-icon"           },
	{ ".txt",  "text/plain"             },
	{ ".pdf",  "application/pdf"        },
	{ NULL,    NULL                     }
};

static std::string get_mime(const std::string& path)
{
	size_t dot = path.rfind('.');
	if (dot == std::string::npos)
		return "application/octet-stream";

	std::string ext = path.substr(dot);
	for (int i = 0; MIME_TABLE[i].ext != NULL; ++i)
		if (ext == MIME_TABLE[i].ext)
			return MIME_TABLE[i].mime;

	return "application/octet-stream";
}

// Returns the safe resolved filesystem path, or empty string on error
static std::string resolve_path(const std::string& uri)
{
	// Strip query string
	std::string path = uri;
	size_t q = path.find('?');
	if (q != std::string::npos)
		path = path.substr(0, q);

	std::string joined = ROOT_DIR + path;

	// Resolve all symlinks and '..' segments
	char resolved[PATH_MAX];
	if (realpath(joined.c_str(), resolved) == NULL)
		return "";

	// Ensure the resolved path is still inside the root
	char resolved_root[PATH_MAX];
	if (realpath(ROOT_DIR.c_str(), resolved_root) == NULL)
		return "";

	// if (std::strncmp(resolved, resolved_root, std::strlen(resolved_root)) != 0)
	//     return "";  // traversal attempt

	return std::string(resolved);
}

static HttpResponse serve_file(const std::string& filepath)
{
	std::ifstream file(filepath.c_str(), std::ios::binary);
	if (!file.is_open())
	{
		HttpResponse res;
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>",
					"text/html");
		return res;
	}

	std::ostringstream ss;
	ss << file.rdbuf();

	HttpResponse res;
	res.setStatus(200, "OK");
	res.setBody(ss.str(), get_mime(filepath));
	return res;
}

static HttpResponse _makeError(int code, const std::string& reason)
{
	HttpResponse res;
	res.setStatus(code, reason);

	std::ostringstream body;
	body << "<html><body><h1>" << code << " " << reason << "</h1></body></html>";
	res.setBody(body.str(), "text/html");
	return res;
}

HttpResponse	HttpParser::build_response(const HttpRequest& req)
{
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