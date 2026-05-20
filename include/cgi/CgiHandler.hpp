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
# define CGI_READ_CHUNKS		4096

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
		void						_parseCgiOutput(HttpResponse& res, const std::string& output) const;

	public:
									CgiHandler(	const HttpRequest& req, const ServerConfig& server, const LocationConfig& loc,
												const std::string& fspath, const std::string& interpreter);
									~CgiHandler();
		void						execute(HttpResponse& res) const;
		static std::string			findInterpreter(const LocationConfig& loc, const std::string& fspath);
};

#endif