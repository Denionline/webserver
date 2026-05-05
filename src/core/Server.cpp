#include "Server.hpp"

Server::Server()
{}

Server::Server( const std::vector<ServerConfig> config ) {
	for (size_t i = 0; i < config.size(); i++) {
		Socket sock(config[i].host, config[i].port);

		m_sockets.push_back(sock);
	}
}

Server::~Server()
{}

void	Server::addSocket( ServerConfig c ) {
	Socket	newSocket(c.host, c.port);

	m_sockets.push_back(newSocket);
}