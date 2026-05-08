#include "Server.hpp"

Server::Server()
{}

Server::Server( const std::vector<ServerConfig> config ) {
	for (size_t i = 0; i < config.size(); i++) {
		Socket sock(config[i]);
		sockets.push_back(sock);
	}
}

Server::~Server()
{}

void	Server::addSocket( Socket s ) {
	sockets.push_back(s);
}