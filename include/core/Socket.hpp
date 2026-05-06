#pragma once

#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>

#include "Config.hpp"
#include <ostream>

class Socket {
	private:
		int	connect( std::string , int );

	public:
		std::string			m_host;
		int					m_port;
		int					m_fd;

		std::string			getHost() const;
		int					getPort() const;

		Socket( void );
		Socket( ServerConfig );
		Socket( std::string , int );
		~Socket();
};

std::ostream& operator<<(std::ostream& stream, Socket const& other);