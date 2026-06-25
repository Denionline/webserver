#ifndef CGIHANDLER_HPP
# define CGIHANDLER_HPP

# include <Config.hpp>
# include <HttpRequest.hpp>
# include <HttpResponse.hpp>
# include <string>
# include <vector>
# include <map>
# include <sstream>
# include <cstring>
# include <cerrno>
# include <csignal>
# include <unistd.h>
# include <sys/wait.h>
# include <sys/stat.h>

# define CGI_TIMEOUT_SECONDS	10
# define CGI_READ_CHUNKS		65536

struct CgiStartResult
{
	int			stdinFd;
	int			stdoutFd;
	pid_t		pid;
	bool		ok;
	std::string	preRead;
	int			exitStatus;
	size_t		stdinWritten;

	CgiStartResult() : stdinFd(-1), stdoutFd(-1), pid(-1), ok(false), exitStatus(-1), stdinWritten(0) {}
};

class CgiHandler
{
	private:
		const HttpRequest&			_req;
		const ServerConfig&			_server;
		const LocationConfig&		_loc;
		std::string					_fspath;
		std::string					_interpreter;
		std::vector<std::string>	_buildEnvStrings() const;
		std::string					_scriptDir() const;
		void						_buildArgv(char* argv[3], std::string& interpStr, std::string& fpathStr) const;

	public:
									CgiHandler(	const HttpRequest& req, const ServerConfig& server, const LocationConfig& loc,
												const std::string& fspath, const std::string& interpreter);
									~CgiHandler();
		CgiStartResult				start() const;
		void						execute(HttpResponse& res) const;
		void						parseCgiOutput(HttpResponse& res, const std::string& output) const;
		static std::string			findInterpreter(const LocationConfig& loc, const std::string& fspath);
};

#endif