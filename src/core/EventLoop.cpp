#include "EventLoop.hpp"

volatile sig_atomic_t SignalHandler::_running = 1;

void EventLoop::RunLoop()
{
	std::vector<Socket> sockets =  this->_server.m_sockets;
	int epollFd = epoll_create(this->_maxEvent);

	if (epollFd == -1)
		throw EpollException(std::string("epoll_create failed: ") + std::strerror(errno));

	struct epoll_event ev, events[this->_maxEvent];

	signal(SIGINT, SignalHandler::handleSignal);
	AddingSockets(sockets, ev, epollFd);
	while (SignalHandler::isRunning())
	{
		int event_count = epoll_wait(epollFd, events, this->_maxEvent, 1000);
		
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
				dispatchClient(events[i].data.fd, events[i].events, epollFd);
		}
		checkTimeouts(epollFd);
	}
	close(epollFd);
	for (size_t i = 0; i < sockets.size(); i++)
		close(sockets[i].m_fd);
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
		ev.data.fd = sockets[i].m_fd;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, sockets[i].m_fd, &ev) == -1)
		{
			std::cerr << "Failed to accept Server # " << i << " (" << sockets[i] << ")" << std::endl;
			continue;
		}
		this->_listenFds[sockets[i].m_fd] = &sockets[i];
		std::cout << "Server #" << i << " (" << sockets[i] 
		<< ") is running, waiting for connections..." << std::endl;
	}
}

void EventLoop::AddingSocketsConection(Socket& socket, int epollFd)
{
	struct sockaddr_in	client_addr;
	socklen_t			ctx_len = sizeof(client_addr);
	struct epoll_event ev;

	int client_sock = accept(socket.m_fd, (struct sockaddr*)&client_addr, &ctx_len);

	if (client_sock > 0)
	{		
		if (set_nonblocking(client_sock) == false)
		{
			std::cerr << "Failing to set client in server " << socket << " (fd=" << client_sock << ") Non Blocking." << std::endl;
			return ;
		}

		ev.events = EPOLLIN | EPOLLOUT;
		ev.data.fd = client_sock;
		if (epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev) == -1)
		{
			std::cerr << "epoll_ctl failed to add the client in server " << socket << " (fd=" << client_sock << ")" << std::endl;
			close(client_sock);
			return ;
		}

		const ServerConfig* srv_cfg = NULL;

		for (size_t si = 0; si < _cfg.servers.size(); ++si)
		{
			if (_cfg.servers[si].host == socket.m_host && _cfg.servers[si].port == socket.m_port)
			{
				srv_cfg = &_cfg.servers[si];
				break ;
			}
		}
		if (!srv_cfg)
		{
			std::cerr << "No ServerConfig found for " << socket << std::endl;
			close(client_sock);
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
		_connections[client_sock] = new Connection(client_sock, *srv_cfg);
		std::cout << "New client connected on server " << socket << " (fd=" << client_sock << ")" << std::endl;
	}
	else
		std::cerr << "Refused client in server " << socket << std::endl;
}

void EventLoop::dispatchClient(int fd, unsigned int events, int epollFd)
{
	std::map<int, Connection*>::iterator	it = _connections.find(fd);

	if (it == _connections.end())
		return ;

	Connection*								conn = it->second;

	if (conn->getState() == STATE_READING && (events & EPOLLIN))
	{
		conn->doRead();
		if (conn->getState() == STATE_PROCESSING)
			conn->doProcess(_cfg);
		if (conn->getState() == STATE_WRITING && (events & EPOLLOUT))
			conn->doWrite();
	}
	else if (conn->getState() == STATE_WRITING && (events & EPOLLOUT))
		conn->doWrite();
	if (conn->getState() == STATE_DISCONNECTING)
		closeConnection(fd, epollFd);
}

void EventLoop::closeConnection(int fd, int epollFd)
{
	epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
	close(fd);

	std::map<int, Connection*>::iterator	it = _connections.find(fd);

	if (it != _connections.end())
	{
		delete it->second;
		_connections.erase(it);
	}
	if (_activeClients.count(fd))
	{
		ClientInfo&		info = _activeClients[fd];

		std::cout << "Client " << info.ip << ":" << info.port << " (fd=" << fd << ") disconnected." << std::endl;
		_activeClients.erase(fd);
	}
}

void EventLoop::checkTimeouts(int epollFd)
{
	time_t									now = std::time(NULL);
	std::vector<int>						toClose;
	std::map<int, Connection*>::iterator	it;

	for (it = _connections.begin(); it != _connections.end(); ++it)
	{
		if (it->second->isTimedOut(now, TIMEOUT_SECONDS))
		{
			std::cout << "Client fd=" << it->first << " timed out after " << TIMEOUT_SECONDS << "s." << std::endl;
			toClose.push_back(it->first);
		}
	}
	for (size_t i = 0; i < toClose.size(); ++i)
		closeConnection(toClose[i], epollFd);
}

EventLoop::EventLoop(const Server& server, const Config& cfg) : _cfg(cfg), _maxEvent(32), _server(server) {}

EventLoop::~EventLoop()
{
	std::map<int, Connection*>::iterator	it;

	for (it = _connections.begin(); it != _connections.end(); ++it)
		delete it->second;
}
