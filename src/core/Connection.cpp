#include <Connection.hpp>

Connection::Connection(int fd, const ServerConfig& cfg)
	: _fd(fd), _state(STATE_READING), _cfg(cfg), _lastActivity(std::time(NULL)), _writePos(0)
{
}

Connection::Connection(const Connection& copy)
	: _fd(copy._fd), _state(copy._state), _cfg(copy._cfg), _lastActivity(copy._lastActivity),
	  _writePos(copy._writePos), _writeBuf(copy._writeBuf), _parser(copy._parser)
{
}

Connection::~Connection()
{
}

Connection &Connection::operator=(const Connection &copy)
{
	if (&copy != this)
	{
		_fd = copy._fd;
		_state = copy._state;
		_lastActivity = copy._lastActivity;
		_writePos = copy._writePos;
		_writeBuf = copy._writeBuf;
		_parser = copy._parser;
		const_cast<ServerConfig&>(_cfg) = copy._cfg;
	}
	return (*this);
}

ConnectionState Connection::getState() const
{
	return _state;
}

int Connection::getFd() const
{
	return _fd;
}

time_t Connection::getLastActivity() const
{
	return _lastActivity;
}

bool Connection::isTimedOut(time_t now, int timeoutSeconds) const
{
	return ((now - _lastActivity) > static_cast<time_t>(timeoutSeconds));
}

void Connection::resetForNextRequest()
{
	_writeBuf.clear();
	_writePos = 0;
	_parser.reset();
	_state = STATE_READING;
}

void Connection::_buildParseErrorResponse()
{
	std::ostringstream oss;
	oss << "HTTP/1.1 400 Bad Request\r\n"
		<< "Content-Type: text/html\r\n"
		<< "Content-Length: 49\r\n"
		<< "Connection: close\r\n"
		<< "\r\n"
		<< "<html><body><h1>400 Bad Request</h1></body></html>";
	_writeBuf = oss.str();
	_writePos = 0;
}

void Connection::doRead()
{
	char buf[READ_CHUNK];
	ssize_t n = recv(_fd, buf, sizeof(buf), 0);

	if (n > 0)
	{
		_lastActivity = std::time(NULL);

		if (!_parser.feed(buf, static_cast<size_t>(n)))
		{
			_buildParseErrorResponse();
			_state = STATE_WRITING;
			return ;
		}

		if (_parser.isComplete())
			_state = STATE_PROCESSING;
	}
	else
	{
		_state = STATE_DISCONNECTING;
	}
}

void Connection::doProcess(const Config& cfg)
{
	if (!_parser.isComplete())
	{
		_buildParseErrorResponse();
		_state = STATE_WRITING;
		return;
	}

	const HttpRequest& req = _parser.getRequest();
	HttpHandler handler;
	HttpResponse res = handler.handleRequest(req, cfg, _cfg);

	_writeBuf = res.serialize();
	_writePos = 0;
	_state = STATE_WRITING;
}

void Connection::doWrite()
{
	if (_writePos >= _writeBuf.size())
		return ;

	ssize_t n = send(_fd, _writeBuf.c_str() + _writePos, _writeBuf.size() - _writePos, 0);

	if (n > 0)
	{
		_writePos += static_cast<size_t>(n);
		_lastActivity = std::time(NULL);
	}
	else
	{
		_state = STATE_DISCONNECTING;
		return ;
	}
	if (_writePos < _writeBuf.size())
		return ;

	const HttpRequest& req = _parser.getRequest();
	std::string connHeader = req.getHeader("connection");

	if (req.getVersion() == "HTTP/1.1" && connHeader != "close")
		resetForNextRequest();
	else
		_state = STATE_DISCONNECTING;
}