#include "Socket.hpp"

Socket::Socket()
{}

Socket::Socket( std::string host , int port ){
	(void)host;
	int	serverSocket = socket(AF_INET, SOCK_STREAM, 0);

	sockaddr_in	serverAddress;
	serverAddress.sin_family = AF_INET;
	serverAddress.sin_port = htons(port);
	serverAddress.sin_addr.s_addr = INADDR_ANY;

	if (host == "0.0.0.0")
			serverAddress.sin_addr.s_addr = INADDR_ANY;
	else
			inet_pton(AF_INET, host.c_str(), &serverAddress.sin_addr);

	bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress));

	listen(serverSocket, 5);
}

Socket::~Socket()
{}
