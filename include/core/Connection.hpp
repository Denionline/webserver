#pragma once

#include <Config.hpp>
#include <Error.hpp>
#include "HttpParser.hpp"
#include "HttpHandler.hpp"

#include <ctime>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <sstream>
#include <iostream>
#include <cstring>

#define READ_CHUNK 4096

enum ConnectionState
{
	STATE_READING,
	STATE_PROCESSING,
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
		std::string				_writeBuf;
		HttpParser				_parser;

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
		void					doProcess(const Config& cfg);
		void					doWrite();
};