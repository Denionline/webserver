#include "EventLoop.hpp"

void EventLoop::RunLoop()
{
	std::vector<Socket> sockets =  this->_server.m_sockets;
	int epollFd = epoll_create(this->_maxEvent);
	struct epoll_event ev, events[this->_maxEvent];

	AddingSockets(sockets, ev, epollFd);
	while (true)
	{
		int event_count = epoll_wait(epollFd, events, this->_maxEvent, -1);

		for (int i = 0; i < event_count; i++)
		{
			int	newConection = 0;

			for (size_t j = 0; j < sockets.size(); j++)
			{
				if (events[i].data.fd == sockets[j].m_fd)
				{
					AddingSocketsConection(sockets[j], epollFd);
					newConection = 1;
				}
			}
			if (!newConection)
				ClientResponse(events[i].data.fd);
		}
	}
	close(epollFd);
	for (size_t i = 0; i < sockets.size(); i++)
		close(sockets[i].m_fd);
}

inline bool EventLoop::set_nonblocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags == -1)
		return false;
	return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

void EventLoop::AddingSockets(std::vector<Socket> &sockets, epoll_event &ev, int &epollFd)
{
	for (size_t i = 0; i < sockets.size(); i++)
	{
		ev.events = EPOLLIN;
		ev.data.fd = sockets[i].m_fd;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, sockets[i].m_fd, &ev) == -1)
		{
			std::cerr << "Failed to accept Server # " << i << " (" << sockets[i] << ")" << std::endl;
			continue;
		}
		std::cout << "Server #" << i << " (" << sockets[i] 
		<< ") is running, waiting for connections..." << std::endl;
	}
}

void EventLoop::AddingSocketsConection(Socket socket, int epollFd)
{
	struct sockaddr_in	client_addr;
	socklen_t			ctx_len = sizeof(client_addr);
	struct epoll_event ev;

	int client_sock = accept(socket.m_fd, (struct sockaddr*)&client_addr, &ctx_len);
	if (client_sock > 0)
	{
		char client_ip[INET_ADDRSTRLEN];
		inet_ntop(AF_INET, &(client_addr.sin_addr), client_ip, INET_ADDRSTRLEN);
		if (set_nonblocking(client_sock) == false)
		{
			std::cerr << "Failing to set client in server " << socket << " (fd=" << client_sock << ") Non Blocking." << std::endl;
			return ;
		}
		ev.events = EPOLLIN | EPOLLET;
		ev.data.fd = client_sock;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev) == -1)
		{
			std::cerr << "epoll_ctl failed to add the client in server " << socket << " (fd=" << client_sock << ")" << std::endl;
			return ;
		}
		std::cout << "New client connected on server " << socket << " (fd=" << client_sock << ")" << std::endl;
	}
	else
		std::cerr << "Refused client in server " << socket << std::endl;
}

void EventLoop::ClientResponse(int event_fd)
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

		if (getsockname(event_fd, (struct sockaddr *)&my_addr, &len) == -1) 
		{
			std::cerr << "Failing to get sockname in ClientResponse." << std::endl;
			return ;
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

EventLoop::EventLoop(const Server &server) : _maxEvent(32), _server(server), _connectedServers(0)
{
}

EventLoop::~EventLoop()
{
}

inline int EventLoop::getConnectedServers() const
{
	return (this->_connectedServers);
}

inline void EventLoop::setConnectedServers(int newValue)
{
	this->_connectedServers = newValue;
}
