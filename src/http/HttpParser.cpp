#include "HttpParser.hpp"

bool	HttpParser::feed(const char* data, size_t len) {

}



#include "HttpParser.hpp"
#include <algorithm>  // std::transform
#include <cctype>     // std::tolower, std::isspace
#include <cstdlib>    // std::atoi
#include <climits>    // PATH_MAX

// ─────────────────────────────────────────────
//  Helpers (file-scope, not exposed in header)
// ─────────────────────────────────────────────

// Trims leading and trailing whitespace from a string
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

// Lowercases a string in-place
static void to_lower(std::string& s)
{
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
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

    // Append incoming bytes to the internal buffer
    _buffer.append(data, len);

    // Drive the state machine forward as far as possible
    // with the bytes currently available
    if (_stage == REQUEST_LINE)
    {
        size_t pos = _buffer.find("\r\n");
        if (pos == std::string::npos)
            return false;  // line not complete yet, wait for more data

        std::string line = _buffer.substr(0, pos);
        _buffer.erase(0, pos + 2);  // consume line + CRLF

        if (!_parseRequestLine(line))
            return false;

        _stage = HEADERS;
    }

    if (_stage == HEADERS)
    {
        size_t pos = _buffer.find("\r\n\r\n");
        if (pos == std::string::npos)
            return false;  // headers not complete yet

        std::string raw_headers = _buffer.substr(0, pos);
        _buffer.erase(0, pos + 4);  // consume headers + blank line

        if (!_parseHeaders(raw_headers))
            return false;

        // A GET or DELETE with no Content-Length has no body
        if (_contentLength == 0 && !_chunked)
        {
            _stage = DONE;
            return true;
        }

        _stage = BODY;
    }

    if (_stage == BODY)
    {
        if (_chunked)
        {
            // Decode chunked body incrementally
            while (true)
            {
                // Each chunk starts with a hex size line
                size_t crlf = _buffer.find("\r\n");
                if (crlf == std::string::npos)
                    return false;  // chunk size line not yet complete

                std::string size_line = _buffer.substr(0, crlf);
                size_t chunk_size = std::strtoul(size_line.c_str(), NULL, 16);

                if (chunk_size == 0)
                {
                    // Terminal chunk — body is complete
                    _stage = DONE;
                    return true;
                }

                // Check we have the full chunk data + trailing CRLF
                if (_buffer.size() < crlf + 2 + chunk_size + 2)
                    return false;  // not enough data yet

                // Append chunk data to body
                _request.body.append(_buffer, crlf + 2, chunk_size);
                _buffer.erase(0, crlf + 2 + chunk_size + 2);
            }
        }
        else
        {
            // Fixed-length body: wait until Content-Length bytes have arrived
            if (_buffer.size() < _contentLength)
                return false;

            _request.body = _buffer.substr(0, _contentLength);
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
    _request = HttpRequest();
    // Note: _buffer is intentionally kept — a keep-alive connection
    // may have already received the first bytes of the next request
    // before reset() is called.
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
    // Split on the first space → method
    size_t first = line.find(' ');
    if (first == std::string::npos)
    {
        _error    = true;
        _errorMsg = "Malformed request line: missing method";
        return false;
    }

    // Split on the second space → uri / version
    size_t second = line.find(' ', first + 1);
    if (second == std::string::npos)
    {
        _error    = true;
        _errorMsg = "Malformed request line: missing URI or version";
        return false;
    }

    _request.method  = line.substr(0, first);
    _request.uri     = line.substr(first + 1, second - first - 1);
    _request.version = line.substr(second + 1);

    // Basic validation
    if (_request.method.empty() || _request.uri.empty() || _request.version.empty())
    {
        _error    = true;
        _errorMsg = "Malformed request line: empty token";
        return false;
    }

    if (_request.version != "HTTP/1.0" && _request.version != "HTTP/1.1")
    {
        _error    = true;
        _errorMsg = "Unsupported HTTP version: " + _request.version;
        return false;
    }

    _splitUri();
    return true;
}

// Parses the entire header block (everything between request line and blank line)
bool HttpParser::_parseHeaders(const std::string& raw_headers)
{
    size_t pos   = 0;
    size_t start = 0;

    while (pos <= raw_headers.size())
    {
        // Find the end of this header line
        size_t eol = raw_headers.find("\r\n", pos);
        std::string line;

        if (eol == std::string::npos)
        {
            // Last line (no trailing CRLF)
            line = raw_headers.substr(start);
            pos  = raw_headers.size() + 1;
        }
        else
        {
            line = raw_headers.substr(start, eol - start);
            pos  = eol + 2;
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

    to_lower(key);
    _request.headers[key] = value;

    // Pick out the headers that affect body parsing
    if (key == "content-length")
        _contentLength = static_cast<size_t>(std::atoi(value.c_str()));

    if (key == "transfer-encoding")
    {
        std::string enc = value;
        to_lower(enc);
        if (enc.find("chunked") != std::string::npos)
            _chunked = true;
    }

    return true;
}

// Splits the raw URI into path and query string
// e.g. "/search?q=hello" → uri stays full, but you could store
// path and query separately here if your design calls for it.
void HttpParser::_splitUri()
{
    // Strip the fragment (#...) if present — clients shouldn't send it,
    // but defensive parsing never hurts
    size_t fragment = _request.uri.find('#');
    if (fragment != std::string::npos)
        _request.uri.erase(fragment);

    // At this point _request.uri holds the clean path + optional query string.
    // If you want to split them, you could store them separately:
    //
    //   size_t q = _request.uri.find('?');
    //   _request.path  = _request.uri.substr(0, q);
    //   _request.query = (q != npos) ? _request.uri.substr(q + 1) : "";
    //
    // For now the full URI is kept as-is; the static file handler
    // strips the query string during path resolution.
}

bool HttpParser::_bodyComplete() const
{
    if (_chunked)
        return _stage == DONE;
    return _request.body.size() >= _contentLength;
}
