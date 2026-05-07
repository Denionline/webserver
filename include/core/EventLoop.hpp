#pragma once

#include "Server.hpp"
#include "Error.hpp"

#include <vector>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sstream>
#include <set>

class EventLoop
{
private:
	std::map<int, Socket*>		_listenFds;
	const int					_maxEvent;
	const Server				_server;
	int							_connectedServers;
	inline static bool			set_nonblocking(int fd);
	void						AddingSockets(std::vector<Socket>& sockets, struct epoll_event& ev, int& epollFd);
	void						AddingSocketsConection(Socket& socket, int epollFd);
	void						ClientResponse(int event_fd);

public:
	EventLoop(const Server& server);
	~EventLoop();

	inline int	getConnectedServers() const;
	inline void	setConnectedServers(int newValue);

	void	RunLoop();
};