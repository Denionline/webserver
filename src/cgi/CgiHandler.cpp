#include <CgiHandler.hpp>
#include <poll.h>
#include <fcntl.h>
#include <ctime>

CgiHandler::CgiHandler(	const HttpRequest& req, const ServerConfig& server, const LocationConfig& loc,
						const std::string& fspath, const std::string& interpreter)
	: _req(req), _server(server), _loc(loc), _fspath(fspath), _interpreter(interpreter) {}

CgiHandler::~CgiHandler() {}

std::string CgiHandler::findInterpreter(const LocationConfig &loc, const std::string &fspath)
{
	size_t dot = fspath.rfind('.');

	if (dot == std::string::npos)
		return ("");

	std::string ext = fspath.substr(dot);
	std::map<std::string, std::string>::const_iterator it = loc.cgi_extensions.find(ext);

	if (it == loc.cgi_extensions.end())
		return ("");
	return (it->second);
}

std::string CgiHandler::_scriptDir() const
{
	size_t slash = _fspath.rfind('/');

	if (slash == std::string::npos || slash == 0)
		return ("/");
	return (_fspath.substr(0, slash));
}

std::vector<std::string> CgiHandler::_buildEnvStrings() const
{
	std::vector<std::string> env;
	std::ostringstream clStream;
	std::string requestPath = _req.getPath();

	clStream << _req.getBody().size();
	env.push_back("REQUEST_METHOD=" + _req.getMethod());
	env.push_back("REQUEST_URI=" + _req.getUri());
	env.push_back("SCRIPT_FILENAME=" + _fspath);
	env.push_back("SCRIPT_NAME=");
	env.push_back("PATH_INFO=" + requestPath);
	env.push_back("PATH_TRANSLATED=" + _fspath);
	env.push_back("QUERY_STRING=" + _req.getQuery());
	env.push_back("CONTENT_TYPE=" + _req.getHeader("content-type"));
	env.push_back("CONTENT_LENGTH=" + clStream.str());
	env.push_back("GATEWAY_INTERFACE=CGI/1.1");
	env.push_back("SERVER_PROTOCOL=" + _req.getVersion());
	env.push_back("SERVER_SOFTWARE=webserv/1.0");
	env.push_back("REMOTE_ADDR=");

	std::string serverName;

	if (_server.server_name.empty())
		serverName = _server.host;
	else
		serverName = _server.server_name;
	env.push_back("SERVER_NAME=" + serverName);

	std::ostringstream portStream;

	portStream << _server.port;
	env.push_back("SERVER_PORT=" + portStream.str());

	const std::map<std::string, std::string>& headers = _req.getHeaders();
	std::map<std::string, std::string>::const_iterator it;

	for (it = headers.begin(); it != headers.end(); ++it)
	{
		std::string key = "HTTP_";

		for (size_t i = 0; i < it->first.size(); ++i)
		{
			char c = it->first[i];

			if (c == '-')
				key += '_';
			else
				key += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		}
		key += '=';
		key += it->second;
		env.push_back(key);
	}
	return (env);
}

void CgiHandler::_buildArgv(char* argv[3], std::string& interpStr, std::string& fpathStr) const
{
	interpStr = _interpreter;
	fpathStr = _fspath;

	std::string interpBase = interpStr;
	size_t lastSlash = interpBase.rfind('/');

	if (lastSlash != std::string::npos)
		interpBase = interpBase.substr(lastSlash + 1);

	bool isPhp = (interpBase.find("php") != std::string::npos);

	argv[0] = const_cast<char*>(interpStr.c_str());
	if (isPhp)
	{
		argv[1] = NULL;
		argv[2] = NULL;
	}
	else
	{
		argv[1] = const_cast<char*>(fpathStr.c_str());
		argv[2] = NULL;
	}
}

void CgiHandler::parseCgiOutput(HttpResponse& res, const std::string& output) const
{
	size_t sep = output.find("\r\n\r\n");
	std::string eol = "\r\n";
	int statusCode = 200;
	std::string statusReason = "OK";
	std::string contentType = "text/html";

	if (sep == std::string::npos)
	{
		sep = output.find("\n\n");
		eol = "\n";
	}
	if (sep == std::string::npos)
	{
		res.setStatus(statusCode, statusReason);
		res.setBody(output, contentType);
		return ;
	}

	std::string headerSection = output.substr(0, sep);
	std::string body = output.substr(sep + eol.size() * 2);
	size_t pos = 0;

	while (pos < headerSection.size())
	{
		size_t lineEnd = headerSection.find(eol, pos);
		std::string line;

		if (lineEnd == std::string::npos)
		{
			line = headerSection.substr(pos);
			pos = headerSection.size();
		}
		else
		{
			line = headerSection.substr(pos, lineEnd - pos);
			pos = lineEnd + eol.size();
		}
		if (line.empty())
			continue ;

		size_t colon = line.find(':');

		if (colon == std::string::npos)
			continue ;

		std::string hKey = line.substr(0, colon);
		std::string hVal = line.substr(colon + 1);
		size_t start = 0;

		while (start < hVal.size() && (hVal[start] == ' ' || hVal[start] == '\t'))
			++start;
		hVal = hVal.substr(start);

		std::string lKey = hKey;

		for (size_t i = 0; i < lKey.size(); ++i)
			lKey[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lKey[i])));
		if (lKey == "status")
		{
			char* endPtr;
			long code = std::strtol(hVal.c_str(), &endPtr, 10);

			if (code >= 100 && code <= 599)
			{
				statusCode = static_cast<int>(code);
				while (*endPtr == ' ')
					++endPtr;
				if (*endPtr != '\0')
					statusReason = endPtr;
			}
		}
		else if (lKey == "content-type")
			contentType = hVal;
		else
			res.setHeader(hKey, hVal);
	}
	res.setStatus(statusCode, statusReason);
	res.setBody(body, contentType);
}

CgiStartResult CgiHandler::start() const
{
	CgiStartResult result;
	std::vector<std::string> envStrings = _buildEnvStrings();
	std::vector<char*> envp;
	(void)_loc;

	for (size_t i = 0; i < envStrings.size(); ++i)
		envp.push_back(const_cast<char*>(envStrings[i].c_str()));
	envp.push_back(NULL);

	std::string interpStr;
	std::string fpathStr;
	char* argv[3];

	_buildArgv(argv, interpStr, fpathStr);

	int stdinPipe[2];
	int stdoutPipe[2];

	if (pipe(stdinPipe) != 0 || pipe(stdoutPipe) != 0)
		return (result);

	pid_t pid = fork();

	if (pid < 0)
	{
		close(stdinPipe[0]);
		close(stdinPipe[1]);
		close(stdoutPipe[0]);
		close(stdoutPipe[1]);
		return (result);
	}
	if (pid == 0)
	{
		close(stdinPipe[1]);
		close(stdoutPipe[0]);

		if (dup2(stdinPipe[0], STDIN_FILENO) < 0)
		{
			close(stdinPipe[0]);
			close(stdoutPipe[1]);
			exit(1);
		}
		close(stdinPipe[0]);
		if (dup2(stdoutPipe[1], STDOUT_FILENO) < 0)
		{
			close(stdoutPipe[1]);
			exit(1);
		}
		close(stdoutPipe[1]);

		std::string dir = _scriptDir();

		if (chdir(dir.c_str()) < 0)
			exit(1);
		execve(argv[0], argv, envp.data());
		exit(1);
	}
	close(stdinPipe[0]);
	close(stdoutPipe[1]);

	fcntl(stdinPipe[1], F_SETFL, O_NONBLOCK);
	fcntl(stdoutPipe[0], F_SETFL, O_NONBLOCK);

	const std::string& body = _req.getBody();
	size_t written = 0;
	bool stdinDone = body.empty();
	if (stdinDone)
		close(stdinPipe[1]);

	bool stdoutDone = false;
	std::string stdoutBuf;
	time_t deadline = std::time(NULL) + CGI_TIMEOUT_SECONDS;

	while (!stdinDone || !stdoutDone)
	{
		if (std::time(NULL) > deadline)
		{
			if (!stdinDone) close(stdinPipe[1]);
			if (!stdoutDone) close(stdoutPipe[0]);
			kill(pid, SIGKILL);
			int st = 0;
			waitpid(pid, &st, 0);
			result.preRead = stdoutBuf;
			result.pid = pid;
			result.exitStatus = st;
			result.ok = true;
			return (result);
		}

		struct pollfd fds[2];
		nfds_t nfds = 0;

		if (!stdinDone)
		{
			fds[nfds].fd = stdinPipe[1];
			fds[nfds].events = POLLOUT;
			fds[nfds].revents = 0;
			++nfds;
		}
		if (!stdoutDone)
		{
			fds[nfds].fd = stdoutPipe[0];
			fds[nfds].events = POLLIN;
			fds[nfds].revents = 0;
			++nfds;
		}

		int ret = poll(fds, nfds, 1000);
		if (ret < 0)
		{
			if (errno == EINTR)
				continue;
			break;
		}
		if (ret == 0)
			continue;

		for (nfds_t i = 0; i < nfds; ++i)
		{
			if (!stdinDone && fds[i].fd == stdinPipe[1] && (fds[i].revents & POLLOUT))
			{
				ssize_t n = write(stdinPipe[1], body.c_str() + written, body.size() - written);
				if (n > 0)
					written += static_cast<size_t>(n);
				if (n <= 0 || written >= body.size())
				{
					close(stdinPipe[1]);
					stdinDone = true;
				}
			}
			if (fds[i].fd == stdoutPipe[0])
			{
				if (fds[i].revents & POLLIN)
				{
					char buf[CGI_READ_CHUNKS];
					ssize_t n = read(stdoutPipe[0], buf, sizeof(buf));
					if (n > 0)
						stdoutBuf.append(buf, static_cast<size_t>(n));
					else
					{
						close(stdoutPipe[0]);
						stdoutDone = true;
					}
				}
				else if (fds[i].revents & (POLLHUP | POLLERR))
				{
					close(stdoutPipe[0]);
					stdoutDone = true;
				}
			}
		}
	}

	if (!stdinDone) close(stdinPipe[1]);
	if (!stdoutDone) close(stdoutPipe[0]);

	result.preRead = stdoutBuf;
	result.stdoutFd = -1;
	result.pid = pid;
	result.ok = true;
	return (result);
}

void CgiHandler::execute(HttpResponse& res) const
{
	CgiStartResult cgi = start();

	if (!cgi.ok)
	{
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
		return ;
	}

	std::string cgiOutput;
	char buf[CGI_READ_CHUNKS];
	ssize_t nr;

	while ((nr = read(cgi.stdoutFd, buf, sizeof(buf))) > 0)
		cgiOutput.append(buf, static_cast<size_t>(nr));
	close(cgi.stdoutFd);

	int status = 0;
	pid_t result = waitpid(cgi.pid, &status, 0);

	if (result < 0)
	{
		kill(cgi.pid, SIGKILL);
		waitpid(cgi.pid, &status, 0);
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
		return ;
	}
	if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
	{
		res.setStatus(500, "Internal Server Error");
		res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
		return ;
	}
	parseCgiOutput(res, cgiOutput);
}