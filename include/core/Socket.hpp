#pragma once

#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>

#include "Config.hpp"
#include <Error.hpp>
#include <ostream>

class Socket {
	private:
		int	bindAndListen( const std::string& host , int port );

	public:
		ServerConfig	config;
		int				fd;

		Socket( void );
		Socket( ServerConfig );
		~Socket();
};

std::ostream& operator<<(std::ostream& stream, Socket const& other);
