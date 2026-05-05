#include "Server.hpp"
#include <ConfigParser.hpp>

#include <fstream>
#include <poll.h>
#include <vector>
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <sys/epoll.h>

#define MAX_EVENTS 16
#define PORT 9000

// void runServer(int serverFd) {
// 	std::vector<struct pollfd> fds;

// 	// Add the server socket as the first entry
// 	struct pollfd	serverPollFd;
// 	serverPollFd.fd      = serverFd;
// 	serverPollFd.events  = POLLIN;  // notify when ready to read (new connection)
// 	serverPollFd.revents = 0;
// 	fds.push_back(serverPollFd);

// 	std::cout << "Server is running, waiting for connections..." << std::endl;
// 	while (true) {
// 			int ready = poll(fds.data(), fds.size(), -1); // -1 = wait forever
// 			if (ready < 0) {
// 					throw std::runtime_error("poll() failed");
// 			}

// 			// Check if the server socket has a new incoming connection
// 			if (fds[0].revents & POLLIN) {
// 					sockaddr_in clientAddr;
// 					socklen_t   clientLen = sizeof(clientAddr);

// 					int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);
// 					if (clientFd < 0) {
// 							std::cerr << "accept() failed" << std::endl;
// 							continue;
// 					}

// 					// Print info about the new client
// 					std::cout << "New client connected: "
// 										<< inet_ntoa(clientAddr.sin_addr)
// 										<< ":" << ntohs(clientAddr.sin_port)
// 										<< " (fd=" << clientFd << ")"
// 										<< std::endl;

// 					// Add the new client to the poll list
// 					struct pollfd clientPollFd;
// 					clientPollFd.fd      = clientFd;
// 					clientPollFd.events  = POLLIN;
// 					clientPollFd.revents = 0;
// 					fds.push_back(clientPollFd);
// 			}
// 	}
// }

bool set_nonblocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags == -1)
		return false;
	return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

void runServer(Server server) 
{
	std::vector<Socket> sockets =  server.m_sockets;
	int epollFd = epoll_create(MAX_EVENTS);
	struct epoll_event ev, events[MAX_EVENTS];

	for (size_t i = 0; i < sockets.size(); i++)
	{
		ev.events = EPOLLIN;
		ev.data.fd = sockets[i].m_fd;
		epoll_ctl(epollFd, EPOLL_CTL_ADD, sockets[i].m_fd, &ev);
		std::cout << "Server connect on port " << sockets[i].m_port << "..." << std::endl;
	}



	while (true)
	{
		int	newConection = 0;
		int event_count = epoll_wait(epollFd, events, MAX_EVENTS, -1);

		for (int i = 0; i < event_count; i++)
		{
			for (size_t j = 0; j < sockets.size(); j++)
			{
				if (events[i].data.fd == sockets[j].m_fd)
				{
					int client_sock = accept(sockets[j].m_fd, NULL, NULL);
					if (client_sock > 0)
					{
						set_nonblocking(client_sock);
	
						ev.events = EPOLLIN | EPOLLET;
						ev.data.fd = client_sock;
						epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev);
						newConection = 1;
						std::cout << "New client connected: " << client_sock << std::endl;
					}
					else
						break;
				}
			}
			if (newConection == 0)
			{
				char buffer[1024] = {0};
				int bytes_read = read(events[i].data.fd, buffer, sizeof(buffer));

				if (bytes_read <= 0)
				{
					std::cout << "Client " << events[i].data.fd << " disconnected." << std::endl;
					close(events[i].data.fd);
				}
				else
				{
					std::cout << "Client " << events[i].data.fd << " says: " << buffer;
					std::string response = "Message received!\n";
					send(events[i].data.fd, response.c_str(), response.size(), 0);
				}
			}
		}
	}

	for (size_t i = 0; i < sockets.size(); i++)
	{
		close(sockets[i].m_fd);
	}
}


Config configTest(char* conf)
{
	Config					result = {};
	std::string			source;
	std::ifstream		file(conf);
	std::ostringstream	buf;

	if (!conf)
	{
		std::cerr << "Error: no config file" << std::endl;
	}
	if (!file.is_open())
	{
		std::cerr << "Error: cannot open '" << conf << "'" << std::endl;
	}

	buf << file.rdbuf();
	source = buf.str();

	try
	{
		ConfigTokenizer		tokenizer(source);
		std::vector<Token>	tokens = tokenizer.tokenize();

		ConfigParser		parser(tokens);

		result = parser.parse();
		return (result);
	}
	catch(const std::exception& e)
	{
		std::cerr << "Config error: " << e.what() << std::endl;
	}
	return (result);
}

int	main( int argc , char *argv[] ) {
	(--argc, ++argv);

	Config	config = configTest(*argv);

	try {
		Server	server(config.servers);

		for (size_t i = 0; i < config.servers.size(); i++)
		{
			runServer(server);
		}
	}
	catch(const std::exception& e) {
		std::cerr << e.what() << '\n';
	}


	return (0);
}