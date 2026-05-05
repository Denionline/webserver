#include "Server.hpp"

#include <poll.h>
#include <vector>
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

void runServer(int serverFd) {
	std::vector<struct pollfd> fds;

	// Add the server socket as the first entry
	struct pollfd	serverPollFd;
	serverPollFd.fd      = serverFd;
	serverPollFd.events  = POLLIN;  // notify when ready to read (new connection)
	serverPollFd.revents = 0;
	fds.push_back(serverPollFd);

	std::cout << "Server is running, waiting for connections..." << std::endl;
	while (true) {
			int ready = poll(fds.data(), fds.size(), -1); // -1 = wait forever
			if (ready < 0) {
					throw std::runtime_error("poll() failed");
			}

			// Check if the server socket has a new incoming connection
			if (fds[0].revents & POLLIN) {
					sockaddr_in clientAddr;
					socklen_t   clientLen = sizeof(clientAddr);

					int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);
					if (clientFd < 0) {
							std::cerr << "accept() failed" << std::endl;
							continue;
					}

					// Print info about the new client
					std::cout << "New client connected: "
										<< inet_ntoa(clientAddr.sin_addr)
										<< ":" << ntohs(clientAddr.sin_port)
										<< " (fd=" << clientFd << ")"
										<< std::endl;

					// Add the new client to the poll list
					struct pollfd clientPollFd;
					clientPollFd.fd      = clientFd;
					clientPollFd.events  = POLLIN;
					clientPollFd.revents = 0;
					fds.push_back(clientPollFd);
			}
	}
}

int	main( void ) {

	ServerConfig	conf1;

	conf1.host = "127.0.0.1";
	conf1.port = 9000;

	Server	server;

	server.addSocket(conf1);

	runServer(server.m_sockets[0].m_fd);
	return (0);
}