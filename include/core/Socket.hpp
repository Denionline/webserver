#pragma once

#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>

#include "Config.hpp"

class Socket {
	private:
		int	connect( std::string , int );

	public:
		int	m_fd;

		Socket( void );
		Socket( ServerConfig );
		Socket( std::string , int );
		~Socket();
};
