#ifndef CONNECTION_HPP
# define CONNECTION_HPP
# include <Config.hpp>
# include <Error.hpp>
# include <ctime>
# include <sys/types.h>
# include <sys/socket.h>
# include <sys/stat.h>
# include <dirent.h>
# include <unistd.h>
# include <sstream>
# include <fstream>
# include <iostream>

# define READ_CHUNK 4096
# define CRLF "\r\n"
# define CRLFCRLF "\r\n\r\n"
# define CRLF_LEN 2
# define CRLFCRLF_LEN 4

enum ConnectionState
{
	STATE_READING,
	STATE_PROCESSING,
	STATE_WRITING,
	STATE_DISCONNECTING
};

struct ParsedRequest
{
	std::string		method;
	std::string		uri;
	std::string		version;
	std::string		body;
	std::string		host;
	size_t			contentLength;
	bool			keepAlive;

	ParsedRequest() : contentLength(0), keepAlive(false) {}
};

class Connection
{
	private:
		int						_fd;
		ConnectionState			_state;
		const ServerConfig&		_cfg;
		time_t					_lastActivity;
		size_t					_writePos;
		std::string				_readBuf;
		std::string				_writeBuf;
		ParsedRequest			_request;

		bool					requestComplete() const;
		bool					parseRequest();
		const LocationConfig*	matchLocation(const Config& cfg) const;
		void					buildErrorResponse(int code, const std::string& reason);
		void					buildGetResponse(const LocationConfig& loc);
		void					buildPostResponse(const LocationConfig& loc);
		void					buildDeleteResponse(const LocationConfig& loc);
		void					formatResponse(int code, const std::string& reason, const std::string& contentType, const std::string& body);
		void					resetForNextRequest();

	public:
								Connection(int fd, const ServerConfig& cfg);
								Connection(const Connection& copy);
								~Connection();
		Connection&				operator=(const Connection& copy);
		ConnectionState			getState() const;
		int						getFd() const;
		time_t					getLastActivity() const;
		bool					isTimedOut(time_t now, int timeoutSeconds) const;
		void					doRead();
		void					doProcess(const Config& cfg);
		void					doWrite();
};

#endif