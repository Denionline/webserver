#include "Server.hpp"

Server::Server()
{}

Server::Server( const std::vector<ServerConfig> config ) {
	std::set<std::string> openedListeners;
	for (size_t i = 0; i < config.size(); i++) {
		std::ostringstream key;
		key << config[i].host << ':' << config[i].port;
		if (openedListeners.count(key.str()))
			continue;
		Socket sock(config[i]);
		sockets.push_back(sock);
		openedListeners.insert(key.str());
	}
}

Server::~Server()
{}

void	Server::addSocket( Socket s ) {
	sockets.push_back(s);
}