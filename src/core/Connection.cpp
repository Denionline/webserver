#include <Connection.hpp>
#include <iostream>

Connection::Connection(int fd, const ServerConfig& cfg)
		: _fd(fd), _state(STATE_READING), _cfg(cfg), _lastActivity(std::time(NULL)), _writePos(0), _bytesReceived(0),
			_writeBuf(), _parser(), _cgiFd(-1), _cgiStdinFd(-1), _cgiStdinWritten(0),
			_cgiPid(-1), _cgiStart(0), _cgiExitStatus(-1), _forceDisconnect(false)
{
}

Connection::Connection(const Connection& copy)
	: _fd(copy._fd), _state(copy._state), _cfg(copy._cfg), _lastActivity(copy._lastActivity),
	  _writePos(copy._writePos), _bytesReceived(copy._bytesReceived), _writeBuf(copy._writeBuf), _parser(copy._parser),
	  _cgiFd(copy._cgiFd), _cgiStdinFd(copy._cgiStdinFd), _cgiStdinWritten(copy._cgiStdinWritten),
	  _cgiPid(copy._cgiPid), _cgiStart(copy._cgiStart), _cgiOutput(copy._cgiOutput),
	  _cgiExitStatus(copy._cgiExitStatus), _forceDisconnect(copy._forceDisconnect)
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
		_cgiStdinFd = copy._cgiStdinFd;
		_cgiStdinWritten = copy._cgiStdinWritten;
		_cgiPid = copy._cgiPid;
		_cgiStart = copy._cgiStart;
		_cgiOutput = copy._cgiOutput;
		_cgiExitStatus = copy._cgiExitStatus;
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

int Connection::getCgiStdinFd() const
{
	return _cgiStdinFd;
}

void Connection::clearCgiStdin()
{
	_cgiStdinFd = -1;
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
	if (_cgiStdinFd >= 0)
	{
		close(_cgiStdinFd);
		_cgiStdinFd = -1;
	}
	_writeBuf.clear();
	_writePos = 0;
	_parser.reset();
	_state = STATE_READING;
	_bytesReceived = 0;
	_forceDisconnect = false;
}

void Connection::_buildParseErrorResponse()
{
	std::cerr << "[DEBUG] fd=" << _fd << " parse error: "
		<< _parser.getError() << std::endl;
	std::ostringstream oss;
	oss << "HTTP/1.1 400 Bad Request\r\n"
		<< "Content-Type: text/html\r\n"
		<< "Content-Length: 50\r\n"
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
			std::cerr << "[DO_READ] fd=" << _fd << " parse failed: "
				<< _parser.getError() << std::endl;
			std::cerr << "[DO_READ] raw data (" << n << " bytes): [";
			for (ssize_t i = 0; i < n && i < 80; ++i)
			{
				if (buf[i] >= 32 && buf[i] < 127)
					std::cerr << buf[i];
				else if (buf[i] == '\r')
					std::cerr << "\\r";
				else if (buf[i] == '\n')
					std::cerr << "\\n";
				else
					std::cerr << "\\x" << std::hex << (unsigned char)buf[i] << std::dec;
			}
			if (n > 80)
				std::cerr << "...";
			std::cerr << "]" << std::endl;
			_buildParseErrorResponse();
			_state = STATE_WRITING;
			return ;
		}

		if (_cfg.client_max_body_size > 0)
		{
			std::string cl = _parser.getRequest().getHeader("Content-Length");
			if (!cl.empty())
			{
				size_t declared = static_cast<size_t>(std::strtoul(cl.c_str(), NULL, 10));
				if (declared > static_cast<size_t>(_cfg.client_max_body_size))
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
			if (_parser.getRequest().getBody().size() > static_cast<size_t>(_cfg.client_max_body_size))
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
	HttpHandler handler;
	CgiStartResult cgiResult;
	HttpResponse res = handler.handleRequest(req, cfg, _cfg, &cgiResult);

	if (cgiResult.ok)
	{
		if (cgiResult.stdoutFd < 0 && cgiResult.stdinFd < 0)
		{
			_cgiOutput = cgiResult.preRead;
			_cgiFd = -1;
			_cgiPid = cgiResult.pid;
			_cgiExitStatus = cgiResult.exitStatus;
			doCgiFinish();
			return (cgiResult);
		}
		_cgiFd = cgiResult.stdoutFd;
		_cgiStdinFd = cgiResult.stdinFd;
		_cgiStdinWritten = cgiResult.stdinWritten;
		_cgiPid = cgiResult.pid;
		_cgiStart = std::time(NULL);
		_cgiOutput = cgiResult.preRead;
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

	if (_forceDisconnect || !_parser.isComplete())
	{
		if (_forceDisconnect)
			std::cerr << "[DEBUG] fd=" << _fd << " force disconnect" << std::endl;
		else
			std::cerr << "[DEBUG] fd=" << _fd << " parse incomplete, disconnecting" << std::endl;
		_state = STATE_DISCONNECTING;
		return ;
	}

	const HttpRequest& req = _parser.getRequest();
	std::string connHeader = req.getHeader("connection");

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
	else if (nr == 0)
		doCgiFinish();
	else if (errno != EAGAIN)
		doCgiFinish();
}

bool Connection::doCgiStdinWrite()
{
	const std::string& body = _parser.getRequest().getBody();

	if (_cgiStdinWritten >= body.size())
	{
		if (_cgiStdinFd >= 0)
		{
			close(_cgiStdinFd);
			_cgiStdinFd = -1;
		}
		return (true);
	}

	ssize_t n = write(_cgiStdinFd, body.c_str() + _cgiStdinWritten, body.size() - _cgiStdinWritten);

	if (n > 0)
		_cgiStdinWritten += static_cast<size_t>(n);
	if (n <= 0 && errno != EAGAIN)
	{
		close(_cgiStdinFd);
		_cgiStdinFd = -1;
		return (true);
	}
	if (_cgiStdinWritten >= body.size())
	{
		close(_cgiStdinFd);
		_cgiStdinFd = -1;
		return (true);
	}
	return (false);
}

void Connection::doCgiFinish()
{
	if (_cgiFd >= 0)
	{
		close(_cgiFd);
		_cgiFd = -1;
	}
	// stdin pipe not closed here — EventLoop handles both close and map cleanup

	int status = 0;
	pid_t result = -2;
	if (_cgiExitStatus >= 0)
	{
		status = _cgiExitStatus;
		result = _cgiPid;
	}
	else if (_cgiPid > 0)
	{
		result = waitpid(_cgiPid, &status, 0);
	}
	_cgiPid = -1;
	_cgiExitStatus = -1;

	HttpResponse res;

	if (result < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
	{
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
	}
	else
	{
		HttpRequest dummyReq;
		ServerConfig dummySrv;
		LocationConfig dummyLoc;
		CgiHandler cgi(dummyReq, dummySrv, dummyLoc, "", "");
		cgi.parseCgiOutput(res, _cgiOutput);
	}
	std::cerr << "[CGI_DONE] fd=" << _fd
		<< " output=" << _cgiOutput.size()
		<< " body=" << res.getBody().size()
		<< std::endl;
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
	if (_cgiFd >= 0)
	{
		close(_cgiFd);
		_cgiFd = -1;
	}
	if (_cgiStdinFd >= 0)
	{
		close(_cgiStdinFd);
		_cgiStdinFd = -1;
	}
	_cgiExitStatus = -1;
	_cgiOutput.clear();
	_forceDisconnect = true;

	HttpResponse res;

	res.setStatus(504, "Gateway Timeout");
	res.setBody("<html><body><h1>504 Gateway Timeout</h1></body></html>\n", "text/html");
	_writeBuf = res.serialize();
	_writePos = 0;
	_state = STATE_WRITING;
}