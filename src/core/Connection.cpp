#include <Connection.hpp>

Connection::Connection(int fd, const ServerConfig& cfg)
		: _fd(fd), _state(STATE_READING), _cfg(cfg), _lastActivity(std::time(NULL)), _writePos(0), _bytesReceived(0),
			_writeBuf(), _parser(), _cgiFd(-1), _cgiPid(-1), _cgiStart(0)
{
}

Connection::Connection(const Connection& copy)
	: _fd(copy._fd), _state(copy._state), _cfg(copy._cfg), _lastActivity(copy._lastActivity),
	  _writePos(copy._writePos), _bytesReceived(copy._bytesReceived), _writeBuf(copy._writeBuf), _parser(copy._parser),
	  _cgiFd(copy._cgiFd), _cgiPid(copy._cgiPid), _cgiStart(copy._cgiStart), _cgiOutput(copy._cgiOutput)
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
		_bytesReceived = copy._bytesReceived;
		_writeBuf = copy._writeBuf;
		_parser = copy._parser;
		_cgiFd = copy._cgiFd;
		_cgiPid = copy._cgiPid;
		_cgiStart = copy._cgiStart;
		_cgiOutput = copy._cgiOutput;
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

int Connection::getCgiFd() const
{
	return _cgiFd;
}

pid_t Connection::getCgiPid() const
{
	return _cgiPid;
}

time_t Connection::getCgiStart() const
{
	return _cgiStart;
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
	_bytesReceived = 0;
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
		_bytesReceived += static_cast<size_t>(n);

		// If we've already received more raw bytes than allowed for the
		// configured max body size, reject immediately.
		if (_cfg.client_max_body_size > 0 && _bytesReceived > static_cast<size_t>(_cfg.client_max_body_size))
		{
			std::ostringstream oss;
			std::string body = "<html><body><h1>413 Payload Too Large</h1></body></html>";
			oss << "HTTP/1.1 413 Payload Too Large\r\n"
				<< "Content-Type: text/html\r\n"
				<< "Content-Length: " << body.size() << "\r\n"
				<< "Connection: close\r\n"
				<< "\r\n"
				<< body;

			_writeBuf = oss.str();
			_writePos = 0;
			_state = STATE_WRITING;
			return ;
		}
		_lastActivity = std::time(NULL);

		if (!_parser.feed(buf, static_cast<size_t>(n)))
		{
			_buildParseErrorResponse();
			_state = STATE_WRITING;
			return ;
		}

		// Enforce configured maximum body size while reading to avoid
		// accepting very large uploads and closing the connection abruptly.
		if (_cfg.client_max_body_size > 0)
		{
			std::string cl = _parser.getRequest().getHeader("Content-Length");
			std::cout << "[DEBUG] doRead: Content-Length header='" << cl << "'" << std::endl;
			if (!cl.empty())
			{
				size_t declared = static_cast<size_t>(std::strtoul(cl.c_str(), NULL, 10));
				if (declared > static_cast<size_t>(_cfg.client_max_body_size))
				{
					std::cout << "[DEBUG] doRead: Declared size " << declared << " exceeds limit " << _cfg.client_max_body_size << std::endl;
					std::ostringstream oss;
					std::string body = "<html><body><h1>413 Payload Too Large</h1></body></html>";
					oss << "HTTP/1.1 413 Payload Too Large\r\n"
						<< "Content-Type: text/html\r\n"
						<< "Content-Length: " << body.size() << "\r\n"
						<< "Connection: close\r\n"
						<< "\r\n"
						<< body;

					_writeBuf = oss.str();
					_writePos = 0;
					_state = STATE_WRITING;
					return ;
				}
			}
			else if (_parser.getRequest().getBody().size() > static_cast<size_t>(_cfg.client_max_body_size))
			{
				std::ostringstream oss;
				std::string body = "<html><body><h1>413 Payload Too Large</h1></body></html>";
				oss << "HTTP/1.1 413 Payload Too Large\r\n"
					<< "Content-Type: text/html\r\n"
					<< "Content-Length: " << body.size() << "\r\n"
					<< "Connection: close\r\n"
					<< "\r\n"
					<< body;

				_writeBuf = oss.str();
				_writePos = 0;
				_state = STATE_WRITING;
				return ;
			}
		}

		if (_parser.isComplete())
			_state = STATE_PROCESSING;
	}
	else
	{
		_state = STATE_DISCONNECTING;
	}
}

CgiStartResult Connection::doProcess(const Config& cfg)
{
	CgiStartResult noResult;

	if (!_parser.isComplete())
	{
		_buildParseErrorResponse();
		_state = STATE_WRITING;
		return (noResult);
	}

	const HttpRequest& req = _parser.getRequest();
	std::cout << "[DEBUG] doProcess: client_max_body_size=" << _cfg.client_max_body_size
			  << " request_body_size=" << req.getBody().size() << std::endl;
	HttpHandler handler;
	CgiStartResult cgiResult;
	HttpResponse res = handler.handleRequest(req, cfg, _cfg, &cgiResult);

	if (cgiResult.ok)
	{
		_cgiFd = cgiResult.stdoutFd;
		_cgiPid = cgiResult.pid;
		_cgiStart = std::time(NULL);
		_cgiOutput.clear();
		_state = STATE_CGI;
		_lastActivity = _cgiStart;
		return (cgiResult);
	}

	_writeBuf = res.serialize();
	_writePos = 0;
	_state = STATE_WRITING;
	return (noResult);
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

	// Log the status line of the response we just sent for debugging.
	{
		size_t pos = _writeBuf.find("\r\n");
		if (pos != std::string::npos)
		{
			std::string statusLine = _writeBuf.substr(0, pos);
			std::cout << "[DEBUG] doWrite: response status='" << statusLine << "'" << std::endl;
		}
	}

	if (req.getVersion() == "HTTP/1.1" && connHeader != "close")
		resetForNextRequest();
	else
		_state = STATE_DISCONNECTING;
}

void Connection::doCgiRead()
{
	char buf[CGI_READ_CHUNKS];
	ssize_t nr = read(_cgiFd, buf, sizeof(buf));

	if (nr > 0)
	{
		_cgiOutput.append(buf, static_cast<size_t>(nr));
		_lastActivity = std::time(NULL);
	}
	else
		doCgiFinish();
}

void Connection::doCgiFinish()
{
	close(_cgiFd);
	_cgiFd = -1;

	int status = 0;
	pid_t result = waitpid(_cgiPid, &status, 0);
	_cgiPid = -1;

	HttpResponse res;

	if (result < 0 || (WIFEXITED(status) && WEXITSTATUS(status) != 0))
	{
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
		return ;
	}
	else
	{
		HttpRequest dummyReq;
		ServerConfig dummySrv;
		LocationConfig dummyLoc;
		CgiHandler cgi(dummyReq, dummySrv, dummyLoc, "", "");
		cgi.parseCgiOutput(res, _cgiOutput);
	}
	_cgiOutput.clear();
	_writeBuf = res.serialize();
	_writePos = 0;
	_state = STATE_WRITING;
}

void Connection::doCgiTimeout()
{
	if (_cgiPid > 0)
	{
		kill(_cgiPid, SIGKILL);
		waitpid(_cgiPid, NULL, 0);
		_cgiPid = -1;
	}
	if (_cgiPid >= 0)
	{
		close(_cgiFd);
		_cgiFd = -1;
	}
	_cgiOutput.clear();

	HttpResponse res;

	res.setStatus(504, "Gateway Timeout");
	res.setBody("<html><body><h1>504 Gateway Timeout</h1></body></html>\n", "text/html");
	_writeBuf = res.serialize();
	_writePos = 0;
	_state = STATE_WRITING;
}