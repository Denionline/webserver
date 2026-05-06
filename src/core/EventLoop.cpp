#include "EventLoop.hpp"

static bool set_nonblocking(int fd);
static void	AddingSockets(std::vector<Socket>& sockets, struct epoll_event& ev, int& epollFd);
static void	AddingSocketsConection(int sockets_fd, int epollFd);
static void	ClientResponse(int event_fd);

void	EventLoop(Server server)
{
	std::vector<Socket> sockets =  server.m_sockets;
	int epollFd = epoll_create(MAX_EVENTS);
	struct epoll_event ev, events[MAX_EVENTS];

	AddingSockets(sockets, ev, epollFd);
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
					AddingSocketsConection(sockets[j].m_fd, epollFd);
					newConection = 1;
				}
			}
			if (!newConection)
				ClientResponse(events[i].data.fd);
		}
	}
	for (size_t i = 0; i < sockets.size(); i++)
		close(sockets[i].m_fd);
}

static bool set_nonblocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags == -1)
		return false;
	return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

static void	AddingSockets(std::vector<Socket>& sockets, struct epoll_event& ev, int& epollFd)
{
	for (size_t i = 0; i < sockets.size(); i++)
	{
		ev.events = EPOLLIN;
		ev.data.fd = sockets[i].m_fd;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, sockets[i].m_fd, &ev) == -1)
			throw(EpollException("epoll_ctl in AddingSockets failed."));
		std::cout << "Server connect on port " << sockets[i].m_port << "..." << std::endl;
	}
}

static void	AddingSocketsConection(int sockets_fd, int epollFd)
{
	struct sockaddr_in	client_addr;
	socklen_t			ctx_len = sizeof(client_addr);
	struct epoll_event ev;

	int client_sock = accept(sockets_fd, (struct sockaddr*)&client_addr, &ctx_len);
	if (client_sock > 0)
	{
		char client_ip[INET_ADDRSTRLEN];
		inet_ntop(AF_INET, &(client_addr.sin_addr), client_ip, INET_ADDRSTRLEN);
		if (set_nonblocking(client_sock) == false)
			throw(EpollException("set_nonblocking fail."));

		ev.events = EPOLLIN | EPOLLET;
		ev.data.fd = client_sock;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev) == -1)
			throw(EpollException("epoll_ctl in AddingSocketsConection failed."));
		std::cout << "New client connected: " << client_sock << std::endl;
	}
	else
		throw(EpollException("accept failed in AddingSocketsConection."));
}

static void	ClientResponse(int event_fd)
{
	char	buffer[1024] = {0};
	int		bytes_read = read(event_fd, buffer, sizeof(buffer));

	if (bytes_read <= 0)
	{
		std::cout << "Client in " << event_fd << " disconnected." << std::endl;
		close(event_fd);
	}
	else
	{
		struct sockaddr_in	my_addr;
		socklen_t			len = sizeof(my_addr);

		if (getsockname(event_fd, (struct sockaddr *)&my_addr, &len) == -1) {
			throw(EpollException("getsockname failed in line 105."));
		}

		unsigned char		*ip = (unsigned char *)&my_addr.sin_addr.s_addr;
		std::stringstream	ss;

		ss << static_cast<int>(ip[0]) << "."
			<< static_cast<int>(ip[1]) << "."
			<< static_cast<int>(ip[2]) << "."
			<< static_cast<int>(ip[3]);

		std::string	ip_str = ss.str();


		int	port = ntohs(my_addr.sin_port);
		std::cout << "Client " << ip_str << ":" << port << " in fd " << event_fd << " says: " << buffer;
		std::string response = "Message received!\n";
		send(event_fd, response.c_str(), response.size(), 0);
	}
}
