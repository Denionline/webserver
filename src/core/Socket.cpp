#include "Socket.hpp"

Socket::Socket( void )
{}

Socket::Socket( ServerConfig c ): config(c) {
	fd = connect(c.host, c.port);
}

Socket::~Socket()
{}

int	Socket::connect( std::string host , int port ) {
	int	fd = -1;

	if ((fd	= socket(AF_INET, SOCK_STREAM, 0)) < 0){
		throw std::runtime_error("Error to open the socket");
	}

	fcntl(fd, F_SETFL, O_NONBLOCK);

	int opt = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	sockaddr_in	serverAddress;
	serverAddress.sin_family = AF_INET;
	serverAddress.sin_port = htons(port);

	if (inet_pton(AF_INET, host.c_str(), &serverAddress.sin_addr) < 0) {
		throw std::runtime_error("Failed to link the host");
	}
	if (bind(fd, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0) {
		throw std::runtime_error("Bind failed");
	}
	if (listen(fd, 5) < 0) {
		throw std::runtime_error("Failed to listen");
	}
	return (fd);
}

std::ostream &operator<<(std::ostream &stream, Socket const &other)
{
	stream << other.config.host << ":" << other.config.port;
	return (stream);
}
