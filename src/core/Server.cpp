#include "Server.hpp"

Server::Server()
{}

Server::Server( const std::vector<ServerConfig> config ) {
	std::map<std::string, int> openedListeners;
	for (size_t i = 0; i < config.size(); i++) {
		std::map<std::string, int>::iterator it = openedListeners.find(config[i].host);
		if (it != openedListeners.end() && it->second == config[i].port)
			continue;
		Socket sock(config[i]);
		sockets.push_back(sock);
		openedListeners[config[i].host] = config[i].port;
	}
}

Server::~Server()
{}

void	Server::addSocket( Socket s ) {
	sockets.push_back(s);
}