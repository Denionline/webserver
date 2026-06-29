#include "Socket.hpp"
#include <unistd.h>

Socket::Socket( void )
{}

Socket::Socket( ServerConfig c ): config(c) {
	fd = bindAndListen(c.host, c.port);
}

Socket::~Socket()
{}

int	Socket::bindAndListen( const std::string& host , int port ) {
	int	sockFd = socket(AF_INET, SOCK_STREAM, 0);

	if (sockFd < 0)
		throw SocketException("failed to open socket");

	if (fcntl(sockFd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(sockFd);
		throw SocketException("failed to set socket non-blocking on " + host);
	}

	int opt = 1;
	setsockopt(sockFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	sockaddr_in	serverAddress;
	serverAddress.sin_family = AF_INET;
	serverAddress.sin_port = htons(port);

	if (inet_pton(AF_INET, host.c_str(), &serverAddress.sin_addr) < 0) {
		throw SocketException("failed to parse host address: " + host);
	}
	if (bind(sockFd, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0) {
		throw SocketException("bind failed on " + host);
	}
	if (listen(sockFd, 128) < 0) {
		throw SocketException("listen failed on " + host);
	}
	return (sockFd);
}

std::ostream &operator<<(std::ostream &stream, Socket const &other)
{
	stream << other.config.host << ":" << other.config.port;
	return (stream);
}
