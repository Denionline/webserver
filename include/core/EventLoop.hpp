#pragma once

#include "Server.hpp"
#include "Error.hpp"

#include <vector>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sstream>

class EventLoop
{
private:
	const int			_maxEvent;
	const Server		_server;
	int					_connectedServers;
	inline static bool	set_nonblocking(int fd);
	static void			AddingSockets(std::vector<Socket>& sockets, struct epoll_event& ev, int& epollFd);
	static void			AddingSocketsConection(Socket socket, int epollFd);
	static void			ClientResponse(int event_fd);

public:
	EventLoop(const Server& server);
	~EventLoop();

	inline int	getConnectedServers() const;
	inline void	setConnectedServers(int newValue);

	void	RunLoop();
};