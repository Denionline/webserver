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

typedef	struct clientContext
{
	std::string	host;
	int			port;
} clientContext;


bool set_nonblocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags == -1)
		return false;
	return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

std::map<int, clientContext> client;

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
		int event_count = epoll_wait(epollFd, events, MAX_EVENTS, -1);
		
		for (int i = 0; i < event_count; i++)
		{
			int	newConection = 0;

			for (size_t j = 0; j < sockets.size(); j++)
			{
				if (events[i].data.fd == sockets[j].m_fd)
				{
					struct sockaddr_in client_addr; 
					socklen_t		ctx_len = sizeof(client_addr);

					int client_sock = accept(sockets[j].m_fd, (struct sockaddr*)&client_addr, &ctx_len);
					if (client_sock > 0)
					{
						char client_ip[INET_ADDRSTRLEN];
  						inet_ntop(AF_INET, &(client_addr.sin_addr), client_ip, INET_ADDRSTRLEN);
						set_nonblocking(client_sock);

						int client_port = ntohs(client_addr.sin_port);

						ev.events = EPOLLIN | EPOLLET;
						ev.data.fd = client_sock;
						epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev);
						newConection = 1;
						client[client_sock] = (clientContext) {.host = client_ip, .port= client_port};
						std::cout << "New client connected: " << client_sock << std::endl;
						break;
					}
				}
			}
			if (!newConection)
			{
				char buffer[1024] = {0};
				int bytes_read = read(events[i].data.fd, buffer, sizeof(buffer));

				if (bytes_read <= 0)
				{
					std::cout << "Client in " << events[i].data.fd << " disconnected." << std::endl;
					close(events[i].data.fd);
				}
				else
				{
					struct sockaddr_in	my_addr;
					socklen_t			len = sizeof(my_addr);
					getsockname(events[i].data.fd, (struct sockaddr *)&my_addr, &len);
					unsigned char	*ip = (unsigned char *)&my_addr.sin_addr.s_addr;
					char			ip_str[16];
					sprintf(ip_str, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);

					int	portno = ntohs(my_addr.sin_port);
					clientContext client_ctx = client[events[i].data.fd];
					std::cout << "Client " << ip_str << ":" << portno << " in fd " << events[i].data.fd << " says: " << buffer;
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