#pragma once

#include <Config.hpp>
#include <Error.hpp>
#include "HttpParser.hpp"
#include "HttpHandler.hpp"
#include <CgiHandler.hpp>

#include <ctime>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <sstream>
#include <iostream>
#include <cstring>

#define READ_CHUNK 65536

enum ConnectionState
{
	STATE_READING,
	STATE_PROCESSING,
	STATE_CGI,
	STATE_WRITING,
	STATE_DISCONNECTING
};

class Connection
{
	private:
		int						_fd;
		ConnectionState			_state;
		const ServerConfig&		_cfg;
		time_t					_lastActivity;
		size_t					_writePos;
		size_t					_bytesReceived;
		std::string				_writeBuf;
		HttpParser				_parser;
		int						_cgiFd;
		int						_cgiStdinFd;
		size_t					_cgiStdinWritten;
		pid_t					_cgiPid;
		time_t					_cgiStart;
		std::string				_cgiOutput;
		int						_cgiExitStatus;
		bool					_forceDisconnect;

		void					_buildParseErrorResponse();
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
		CgiStartResult			doProcess(const Config& cfg);
		void					doWrite();
		void					doCgiRead();
		bool					doCgiStdinWrite();
		void					doCgiFinish();
		void					doCgiTimeout();
		int						getCgiFd() const;
		int						getCgiStdinFd() const;
		pid_t					getCgiPid() const;
		time_t					getCgiStart() const;
		void					clearCgiStdin();
};