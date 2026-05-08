#pragma once

#include <vector>
#include <map>

#include "Socket.hpp"

class Server {
	public:
		std::vector<Socket>	sockets;

		Server();
		Server( const std::vector<ServerConfig> );
		~Server();

		void	addSocket( Socket );
};
