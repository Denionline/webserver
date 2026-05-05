#pragma once

#include <vector>
#include <map>

#include "Socket.hpp"

class Server {
	public:
		std::vector<Socket>	m_sockets;

		Server();
		Server( const std::vector<ServerConfig> );
		~Server();

		void	addSocket( ServerConfig );
};
