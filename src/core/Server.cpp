#include "Server.hpp"


Server::Server()
{}

Server::Server( const std::vector<ServerConfig> config ) {
	for (size_t i = 0; i < config.size(); i++) {

		Socket sock(config[i].host, config[i].port);
		sockets.push_back(sock);

		// eventLoop.addSocket(sock._fd);
	}
}

Server::~Server()
{}
