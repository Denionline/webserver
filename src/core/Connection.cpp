#include <Connection.hpp>

Connection::Connection(int fd, const ServerConfig& cfg) :
	_fd(fd), _state(STATE_READING), _cfg(cfg), _lastActivity(std::time(NULL)), _writePos(0) {}

Connection::Connection(const Connection& copy) :
	_fd(copy._fd), _state(copy._state), _cfg(copy._cfg), _lastActivity(copy._lastActivity), _writePos(copy._writePos) {}

Connection::~Connection() {}

Connection &Connection::operator=(const Connection &copy)
{
	if (&copy != this)
	{
		_fd = copy._fd;
		_state = copy._state;
		_lastActivity = copy._lastActivity;
		const_cast<ServerConfig&>(_cfg) = copy._cfg;
		_writePos = copy._writePos;
	}
	return (*this);
}

ConnectionState Connection::getState() const
{
	return (_state);
}

int Connection::getFd() const
{
	return (_fd);
}

time_t Connection::getLastActivity() const
{
	return (_lastActivity);
}

bool Connection::isTimedOut(time_t now, int timeoutSeconds) const
{
	return ((now - _lastActivity) > static_cast<time_t>(timeoutSeconds));
}

void Connection::resetForNextRequest()
{
	_readBuf.clear();
	_writeBuf.clear();
	_writePos = 0;
	_request = ParsedRequest();
	_state = STATE_READING;
}

void Connection::doRead()
{
	char		buf[READ_CHUNK];
	ssize_t		n = recv(_fd, buf, sizeof(buf), 0);

	if (n > 0)
	{
		_readBuf.append(buf, static_cast<size_t>(n));
		_lastActivity = std::time(NULL);

		if (requestComplete())
			_state = STATE_PROCESSING;
	}
	else
		_state = STATE_DISCONNECTING;
}

bool Connection::parseRequest()
{
	size_t	headerEnd = _readBuf.find(CRLFCRLF);

	if (headerEnd == std::string::npos)
		return (false);

	std::string		headerSection = _readBuf.substr(0, headerEnd);

	_request.body = _readBuf.substr(headerEnd + CRLFCRLF_LEN);

	size_t	lineEnd = headerSection.find(CRLF);

	if (lineEnd == std::string::npos)
		return (false);

	std::string			requestLine = headerSection.substr(0, lineEnd);
	std::istringstream	rls(requestLine);

	rls >> _request.method >> _request.uri >> _request.version;
	if (_request.method.empty() || _request.uri.empty() || _request.version.empty())
		return (false);

	std::string			headersRaw = headerSection.substr(lineEnd + CRLF_LEN);
	std::string			hline;
	std::istringstream	hstream(headersRaw);

	_request.keepAlive = (_request.version == "HTTP/1.1");
	_request.contentLength = 0;

	while (std::getline(hstream, hline))
	{
		if (!hline.empty() && hline[hline.size() - 1] == '\r')
			hline.erase(hline.size() - 1);

		size_t	colon = hline.find(':');

		if (colon == std::string::npos)
			continue ;

		std::string		key = hline.substr(0, colon);
		std::string		value = hline.substr(colon + 1);
		size_t			vs = value.find_first_not_of(" \t");

		if (vs != std::string::npos)
			value = value.substr(vs);

		std::string		lkey = key;

		for (size_t i = 0; i < lkey.size(); ++i)
			lkey[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lkey[i])));

		if (lkey == "host")
			_request.host = value;
		else if (lkey == "content-length")
		{
			std::istringstream	cls(value);
			cls >> _request.contentLength;
		}
		else if (lkey == "connection")
		{
			std::string		lval = value;

			for (size_t i = 0; i < lval.size(); ++i)
				lval[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lval[i])));
			if (lval.find("keep-alive") != std::string::npos)
				_request.keepAlive = true;
			else if (lval.find("close") != std::string::npos)
				_request.keepAlive = false;
		}
	}
	return (true);
}

bool Connection::requestComplete() const
{
	size_t	headerEnd = _readBuf.find(CRLFCRLF);

	if (headerEnd == std::string::npos)
		return (false);

	std::string		lowerHdr = _readBuf.substr(0, headerEnd);
	std::string		search = "content-length:";
	std::string		lowerCopy = lowerHdr;

	for (size_t i = 0; i < lowerCopy.size(); ++i)
		lowerCopy[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lowerCopy[i])));

	size_t	clPos = lowerCopy.find(search);

	if (clPos == std::string::npos)
		return (true);

	size_t	valStart = clPos + search.size();

	while (valStart < lowerCopy.size() && lowerCopy[valStart] == ' ')
		++valStart;

	size_t			valEnd = lowerCopy.find(CRLF, valStart);
	std::string		clStr;

	if (valEnd == std::string::npos)
		clStr = lowerCopy.substr(valStart);
	else
		clStr = lowerCopy.substr(valStart, valEnd - valStart);

	std::istringstream	iss(clStr);
	size_t				contentLength = 0;

	iss >> contentLength;

	size_t	bodyStart = headerEnd + CRLFCRLF_LEN;
	size_t	bodyReceived = _readBuf.size() - bodyStart;

	return (bodyReceived >= contentLength);
}

void Connection::doProcess(const Config& cfg)
{
	if (!parseRequest())
	{
		buildErrorResponse(400, "Bad Request");
		_state = STATE_WRITING;
		return ;
	}
	if (_cfg.client_max_body_size > 0 && _request.body.size() > _cfg.client_max_body_size)
	{
		buildErrorResponse(413, "Request Entity Too Large");
		_state = STATE_WRITING;
		return ;
	}

	const LocationConfig*	loc = matchLocation(cfg);

	if (!loc)
	{
		buildErrorResponse(404, "Not Found");
		_state = STATE_WRITING;
		return ;
	}
	if (!loc->redirect.empty())
	{
		std::map<int, std::string>::const_iterator	it = loc->redirect.begin();
		std::ostringstream							oss;

		oss << "HTTP/1.1 " << it->first
			<< " Moved" << CRLF
			<< "Location: " << it->second << CRLF
			<< "Content-Length: 0" << CRLF
			<< "Connection: close" << CRLFCRLF;
		_writeBuf = oss.str();
		_writePos = 0;
		_state = STATE_WRITING;
		return ;
	}

	bool	methodOk = false;

	for (size_t i = 0; i < loc->methods.size(); ++i)
	{
		if (loc->methods[i] == _request.method)
		{
			methodOk = true;
			break ;
		}
	}
	if (!methodOk)
	{
		buildErrorResponse(405, "Method Not Allowed");
		_state = STATE_WRITING;
		return ;
	}
	if (_request.method == "GET")
		buildGetResponse(*loc);
	else if (_request.method == "POST")
		buildPostResponse(*loc);
	else if (_request.method == "DELETE")
		buildDeleteResponse(*loc);
	else
		buildErrorResponse(501, "Not Implemented");
	_writePos = 0;
	_state = STATE_WRITING;
}

const LocationConfig* Connection::matchLocation(const Config& cfg) const
{
	const LocationConfig*	best = NULL;
	size_t					bestLen = 0;

	for (size_t si = 0; si < cfg.servers.size(); ++si)
	{
		const ServerConfig&		srv = cfg.servers[si];

		if (srv.host != _cfg.host || srv.port != _cfg.port)
			continue ;
		for (size_t li = 0; li < srv.locations.size(); ++li)
		{
			const LocationConfig&	loc = srv.locations[li];
			const std::string&		lpath = loc.path;

			if (_request.uri.compare(0, lpath.size(), lpath) != 0)
				continue ;

			size_t					after = lpath.size();
			if (after < _request.uri.size() && _request.uri[after] != '/' && lpath != "/")
				continue ;
			if (lpath.size() > bestLen)
			{
				best = &loc;
				bestLen = lpath.size();
			}
		}
	}
	return (best);
}

void Connection::buildGetResponse(const LocationConfig& loc)
{
	std::string		rel = _request.uri.substr(loc.path.size());

	if (rel.empty() || rel[0] != '/')
		rel = "/" + rel;

	std::string		fspath = "." + loc.root + rel;

	if (fspath.size() > 1 && fspath[fspath.size() - 1] == '/')
		fspath.erase(fspath.size() - 1);

	struct stat		st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		buildErrorResponse(404, "Not Found");
		return ;
	}
	if (S_ISREG(st.st_mode))
	{
		std::ifstream	ifs(fspath.c_str(), std::ios::binary);

		if (!ifs.is_open())
		{
			buildErrorResponse(403, "Forbidden");
			return ;
		}

		std::ostringstream	contents;

		contents << ifs.rdbuf();
		formatResponse(200, "OK", "text/html", contents.str());
		return ;
	}
	if (S_ISDIR(st.st_mode))
	{
		if (!loc.index.empty())
		{
			std::string		idx = fspath + "/" + loc.index;
			std::ifstream	ifs(idx.c_str(), std::ios::binary);

			if (ifs.is_open())
			{
				std::ostringstream	contents;

				contents << ifs.rdbuf();
				formatResponse(200, "OK", "text/html", contents.str());
				return ;
			}
		}
		if (loc.autoindex)
		{
			DIR*				dir = opendir(fspath.c_str());

			if (!dir)
			{
				buildErrorResponse(403, "Forbidden");
				return ;
			}

			std::ostringstream	html;

			html	<< "<html><head><title>Index of " << _request.uri
					<< "</title></head><body>\n"
					<< "<h1>Index of " << _request.uri
					<< "</h1><hr><pre>\n";

			struct dirent*		entry;

			while ((entry = readdir(dir)) != NULL)
			{
				std::string		name = entry->d_name;

				html << "<a href=\"" << _request.uri;
				if (_request.uri[_request.uri.size() - 1] != '/')
					html << "/";
				html << name << "\">" << name << "</a>\n";
			}
			closedir(dir);
			html << "</pre><hr></body></html>\n";
			formatResponse(200, "OK", "text/html", html.str());
			return ;
		}
		buildErrorResponse(403, "Forbidden");
		return ;
	}
	buildErrorResponse(404, "Not Found");
}

void Connection::buildPostResponse(const LocationConfig& loc)
{
	if (!loc.upload_dir.empty())
	{
		std::string		filename = _request.uri;
		size_t			slash = filename.rfind('/');

		if (slash != std::string::npos)
			filename = filename.substr(slash + 1);
		if (filename.empty())
		{
			std::ostringstream	ts;

			ts << std::time(NULL);
			filename = "upload_" + ts.str();
		}

		std::string		dest = loc.upload_dir + "/" + filename;
		std::ofstream	ofs(dest.c_str(), std::ios::binary);

		if (!ofs.is_open())
		{
			buildErrorResponse(500, "Internal Server Error");
			return ;
		}
		ofs.write(_request.body.c_str(), static_cast<std::streamsize>(_request.body.size()));
		if (!ofs)
		{
			buildErrorResponse(500, "Internal Server Error");
			return ;
		}
		formatResponse(201, "Created", "text/plain", "File uploaded: " + filename + "\n");
		return ;
	}
	formatResponse(204, "No Content", "text/plain", "");
}

void Connection::buildDeleteResponse(const LocationConfig& loc)
{
	std::string		rel = _request.uri.substr(loc.path.size());

	if (rel.empty() || rel[0] != '/')
		rel = "/" + rel;

	std::string		fspath = loc.root + rel;
	struct stat		st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		buildErrorResponse(404, "Not Found");
		return ;
	}
	if (!S_ISREG(st.st_mode))
	{
		buildErrorResponse(403, "Forbidden");
		return ;
	}
	if (std::remove(fspath.c_str()) != 0)
	{
		buildErrorResponse(403, "Forbidden");
		return ;
	}
	formatResponse(200, "OK", "text/plain", "File deleted.\n");
}

void Connection::buildErrorResponse(int code, const std::string& reason)
{
	std::map<int, std::string>::const_iterator	it = _cfg.error_pages.find(code);

	if (it != _cfg.error_pages.end())
	{
		std::string		path = it->second;
		std::ifstream	ifs(path.c_str(), std::ios::binary);

		if (ifs.is_open())
		{
			std::ostringstream	contents;

			contents << ifs.rdbuf();
			formatResponse(code, reason, "text/html", contents.str());
			return ;
		}
	}

	std::ostringstream	body;

	body	<< "<html><head><title>"
			<< code << " "
			<< reason << "</title></head>" << "<body><h1>"
			<< code << " "
			<< reason << "</h1></body></html>\n";
	formatResponse(code, reason, "text/html", body.str());
}

void Connection::formatResponse(int code, const std::string& reason, const std::string& contentType, const std::string& body)
{
	std::ostringstream	oss;

	oss << "HTTP/1.1 "
		<< code << " "
		<< reason << CRLF
		<< "Content-Type: " << contentType << CRLF
		<< "Content-Length: " << body.size() << CRLF
		<< "Connection: ";
	if (_request.keepAlive)
		oss << "keep-alive" << CRLF;
	else
		oss << "close" << CRLF;
	oss << CRLF << body;
	_writeBuf = oss.str();
}

void Connection::doWrite()
{
	while (_writePos < _writeBuf.size())
	{
		ssize_t		n = send(_fd, _writeBuf.c_str() + _writePos, _writeBuf.size() - _writePos, 0);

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
	}
	if (_request.keepAlive)
		resetForNextRequest();
	else
		_state = STATE_DISCONNECTING;
}