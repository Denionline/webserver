#include "EventLoop.hpp"

volatile sig_atomic_t	g_running = 1;

static void handle_signal(int sig)
{
    (void)sig;
    g_running = 0;
}

void EventLoop::RunLoop()
{
	std::vector<Socket> sockets =  this->_server.sockets;
	int epollFd = epoll_create(this->_maxEvent);
	struct epoll_event ev, events[this->_maxEvent];

	signal(SIGINT, handle_signal);
	AddingSockets(sockets, ev, epollFd);
	while (g_running)
	{
		int event_count = epoll_wait(epollFd, events, this->_maxEvent, -1);

		if (event_count == -1)
		{
			if (errno == EINTR)
				continue;
			break;
		}
		for (int i = 0; i < event_count; i++)
		{
			if (this->_listenFds.count(events[i].data.fd))
			{
				Socket*	s = this->_listenFds[events[i].data.fd];
				AddingSocketsConection(*s, epollFd);
			}
			else
				ClientResponse(events[i].data.fd);
		}
	}
	close(epollFd);
	for (size_t i = 0; i < sockets.size(); i++)
		close(sockets[i].fd);
	std::cout << std::endl << "Ending Server..." << std::endl;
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
		ev.data.fd = sockets[i].fd;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, sockets[i].fd, &ev) == -1)
		{
			std::cerr << "Failed to accept Server # " << i << " (" << sockets[i] << ")" << std::endl;
			continue;
		}
		this->_listenFds[sockets[i].fd] = &sockets[i];
		std::cout << "Server #" << i << " (" << sockets[i]
		<< ") is running, waiting for connections..." << std::endl;
	}
}

void EventLoop::AddingSocketsConection(Socket& socket, int epollFd)
{
	struct sockaddr_in	client_addr;
	socklen_t			ctx_len = sizeof(client_addr);
	struct epoll_event ev;

	int client_sock = accept(socket.fd, (struct sockaddr*)&client_addr, &ctx_len);
	if (client_sock > 0)
	{
		if (set_nonblocking(client_sock) == false)
		{
			std::cerr << "Failing to set client in server " << socket << " (fd=" << client_sock << ") Non Blocking." << std::endl;
			return ;
		}

		ev.events = EPOLLIN;
		ev.data.fd = client_sock;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev) == -1)
		{
			std::cerr << "epoll_ctl failed to add the client in server " << socket << " (fd=" << client_sock << ")" << std::endl;
			return ;
		}

		unsigned char		*ip = (unsigned char *)&client_addr.sin_addr.s_addr;
		std::stringstream	ss;

		ss << static_cast<int>(ip[0]) << "."
			<< static_cast<int>(ip[1]) << "."
			<< static_cast<int>(ip[2]) << "."
			<< static_cast<int>(ip[3]);
		ClientInfo	info = {.ip = ss.str(), .port = ntohs(client_addr.sin_port)};
		this->_activeClients[client_sock] = info;
		std::cout << "New client connected on server " << socket << " (fd=" << client_sock << ")" << std::endl;
	}
	else
		std::cerr << "Refused client in server " << socket << std::endl;
}

void EventLoop::ClientResponse(int event_fd)
{
	char	buffer[MAX_BUFFER] = {0};
	int		bytes_read = read(event_fd, buffer, sizeof(buffer));

	if (bytes_read <= 0)
	{
		_activeClients.erase(event_fd);
		close(event_fd);
		std::cout << "Client in " << event_fd << " disconnected." << std::endl;
	}
	else
	{
		if (_activeClients.count(event_fd))
		{
			// ClientInfo	&info = _activeClients[event_fd];
			// std::cout << "Client " << info.ip << ":" << info.port << " in fd " << event_fd << " says: " << buffer;

			m_parser.reset();

			m_parser.feed(buffer, bytes_read);
			HttpRequest	req = m_parser.getRequest();

			std::cout << req << std::endl;
		}

		std::string response = "Message received!\n";
		send(event_fd, response.c_str(), response.size(), 0);
	}
}

EventLoop::EventLoop( const Server &server ) : _maxEvent(32), _server(server)
{
}

EventLoop::~EventLoop()
{
}
