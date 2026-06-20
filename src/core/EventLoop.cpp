#include "EventLoop.hpp"

void EventLoop::RunLoop()
{
	std::vector<Socket> sockets =  this->_server.sockets;
	int epollFd = epoll_create(MAX_EVENTS);

	if (epollFd == -1)
		throw EpollException(std::string("epoll_create failed: ") + std::strerror(errno));

	struct epoll_event ev, events[MAX_EVENTS];

	signal(SIGINT, SignalHandler::handleSignal);
	AddingSockets(sockets, ev, epollFd);
	while (SignalHandler::isRunning())
	{
		int event_count = epoll_wait(epollFd, events, MAX_EVENTS, 1000);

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
				AddingSocketsConnection(*s, epollFd);
			}
			else
				dispatchClient(events[i].data.fd, events[i].events, epollFd);
		}
		checkTimeouts(epollFd);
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

void EventLoop::AddingSocketsConnection(Socket& socket, int epollFd)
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
			if (_cfg.servers[si].host == socket.config.host && _cfg.servers[si].port == socket.config.port)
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

		ClientInfo	info;

		info.ip = ss.str();
		info.port = ntohs(client_addr.sin_port);
		this->_activeClients[client_sock] = info;
		_connections[client_sock] = new Connection(client_sock, *srv_cfg);
		std::cout << "New client connected on server " << socket << " (fd=" << client_sock << ")" << std::endl;
	}
	else
		std::cerr << "Refused client in server " << socket << std::endl;
}

void EventLoop::dispatchClient(int fd, unsigned int events, int epollFd)
{
	{
		std::map<int, int>::iterator			cgiIt = _cgiFdToClientFd.find(fd);

		if (cgiIt != _cgiFdToClientFd.end())
		{
			int										clientFd = cgiIt->second;
			std::map<int, Connection*>::iterator	connIt = _connections.find(clientFd);

			if (connIt == _connections.end())
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
				close(fd);
				_cgiFdToClientFd.erase(cgiIt);
				return ;
			}

			Connection*								conn = connIt->second;

			conn->doCgiRead();
			if (conn->getState() != STATE_CGI)
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
				_cgiFdToClientFd.erase(cgiIt);

				// Close stdin pipe if still open (CGI finished via stdout EOF
				// before stdin write completed — doCgiFinish leaves stdin open)
				{
					int stdinFd = conn->getCgiStdinFd();
					if (stdinFd >= 0)
					{
						epoll_ctl(epollFd, EPOLL_CTL_DEL, stdinFd, NULL);
						_cgiStdinFdToClientFd.erase(stdinFd);
						close(stdinFd);
						conn->clearCgiStdin();
					}
					else
					{
						// stdin already closed by doCgiStdinWrite; clean any stale map entry
						std::map<int, int>::iterator	sit = _cgiStdinFdToClientFd.begin();
						while (sit != _cgiStdinFdToClientFd.end())
						{
							if (sit->second == clientFd)
								_cgiStdinFdToClientFd.erase(sit++);
							else
								++sit;
						}
					}
				}
			}
			if (conn->getState() == STATE_DISCONNECTING)
				closeConnection(clientFd, epollFd);
			return ;
		}
	}

	{
		std::map<int, int>::iterator			stdinIt = _cgiStdinFdToClientFd.find(fd);

		if (stdinIt != _cgiStdinFdToClientFd.end())
		{
			int										clientFd = stdinIt->second;
			std::map<int, Connection*>::iterator	connIt = _connections.find(clientFd);

			if (connIt == _connections.end())
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
				close(fd);
				_cgiStdinFdToClientFd.erase(stdinIt);
				return ;
			}

			Connection*								conn = connIt->second;

			if (conn->doCgiStdinWrite())
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
				_cgiStdinFdToClientFd.erase(stdinIt);
			}
			if (conn->getState() == STATE_DISCONNECTING)
				closeConnection(clientFd, epollFd);
			return ;
		}
	}

	std::map<int, Connection*>::iterator	it = _connections.find(fd);

	if (it == _connections.end())
		return ;

	Connection*								conn = it->second;

	if (conn->getState() == STATE_READING && (events & EPOLLIN))
	{
		conn->doRead();
		if (conn->getState() == STATE_PROCESSING)
		{
			CgiStartResult	cgiResult = conn->doProcess(_cfg);

			if (cgiResult.ok)
			{
				if (cgiResult.stdoutFd < 0 && cgiResult.stdinFd < 0)
				{
					if (conn->getState() == STATE_DISCONNECTING)
						closeConnection(fd, epollFd);
					return ;
				}

				bool allOk = true;

				if (cgiResult.stdoutFd >= 0)
				{
					struct epoll_event	pipeEv;

					pipeEv.events = EPOLLIN;
					pipeEv.data.fd = cgiResult.stdoutFd;
					if (epoll_ctl(epollFd, EPOLL_CTL_ADD, cgiResult.stdoutFd, &pipeEv) == 0) {
						_cgiFdToClientFd[cgiResult.stdoutFd] = fd;
					}
					else
					{
						close(cgiResult.stdoutFd);
						allOk = false;
					}
				}
				if (cgiResult.stdinFd >= 0)
				{
					struct epoll_event	stdinEv;

					stdinEv.events = EPOLLOUT;
					stdinEv.data.fd = cgiResult.stdinFd;
					if (epoll_ctl(epollFd, EPOLL_CTL_ADD, cgiResult.stdinFd, &stdinEv) == 0) {
						_cgiStdinFdToClientFd[cgiResult.stdinFd] = fd;
					}
					else
					{
						close(cgiResult.stdinFd);
						allOk = false;
					}
				}
				if (!allOk)
				{
					if (cgiResult.stdoutFd >= 0)
					{
						_cgiFdToClientFd.erase(cgiResult.stdoutFd);
						close(cgiResult.stdoutFd);
					}
					kill(cgiResult.pid, SIGKILL);
					waitpid(cgiResult.pid, NULL, 0);
					conn->doCgiTimeout();
				}
				return ;
			}
		}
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
		Connection*		conn = it->second;

		if (conn->getState() == STATE_CGI)
		{
			int		pipeFd = conn->getCgiFd();

			if (pipeFd >= 0)
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, pipeFd, NULL);
				_cgiFdToClientFd.erase(pipeFd);
			}
			int		stdinPipeFd = conn->getCgiStdinFd();

			if (stdinPipeFd >= 0)
			{
				epoll_ctl(epollFd, EPOLL_CTL_DEL, stdinPipeFd, NULL);
				_cgiStdinFdToClientFd.erase(stdinPipeFd);
			}
			conn->doCgiTimeout();
		}
		delete conn;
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
	std::vector<int>						timedOutPipes;
	std::map<int, Connection*>::iterator	it;

	for (it = _connections.begin(); it != _connections.end(); ++it)
	{
		Connection*		conn = it->second;

		if (conn->getState() == STATE_CGI)
		{
			if ((now - conn->getCgiStart()) > static_cast<time_t>(CGI_TIMEOUT_SECONDS))
			{
				std::cout << "CGI timed out on client fd=" << it->first << " after " << CGI_TIMEOUT_SECONDS << "s." << std::endl;

				int pipeFd = conn->getCgiFd();

				if (pipeFd >= 0)
				{
					epoll_ctl(epollFd, EPOLL_CTL_DEL, pipeFd, NULL);
					timedOutPipes.push_back(pipeFd);
				}
				int stdinPipeFd = conn->getCgiStdinFd();
				if (stdinPipeFd >= 0)
				{
					epoll_ctl(epollFd, EPOLL_CTL_DEL, stdinPipeFd, NULL);
					timedOutPipes.push_back(stdinPipeFd);
				}
				conn->doCgiTimeout();
			}
			continue ;
		}
		if (it->second->isTimedOut(now, TIMEOUT_SECONDS))
		{
			std::cout << "Client fd=" << it->first << " timed out after " << TIMEOUT_SECONDS << "s." << std::endl;
			toClose.push_back(it->first);
		}
	}
	for (size_t i = 0; i < timedOutPipes.size(); ++i)
	{
		_cgiFdToClientFd.erase(timedOutPipes[i]);
		_cgiStdinFdToClientFd.erase(timedOutPipes[i]);
	}
	for (size_t i = 0; i < toClose.size(); ++i)
		closeConnection(toClose[i], epollFd);
}

EventLoop::EventLoop(const Server& server, const Config& cfg) : _cfg(cfg), _server(server) {}

EventLoop::~EventLoop()
{
	std::map<int, Connection*>::iterator	it;

	for (it = _connections.begin(); it != _connections.end(); ++it)
		delete it->second;
}
