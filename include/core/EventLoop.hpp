#pragma once

#include "Server.hpp"
#include "Error.hpp"
#include "HttpParser.hpp"
#include <Connection.hpp>
#include <SignalHandler.hpp>
#include <CgiHandler.hpp>

#include <vector>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sstream>
#include <csignal>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <set>

#define MAX_BUFFER 1024
#define MAX_EVENTS 32
#define TIMEOUT_SECONDS 30

struct ClientInfo
{
	std::string ip;
	int			port;
};

class EventLoop
{
private:
	std::map<int, Socket*>		_listenFds;
	std::map<int, ClientInfo>	_activeClients;
	const Config&				_cfg;
	const Server				_server;
	std::map<int, Connection*>	_connections;
	std::map<int, int>			_cgiFdToClientFd;
	std::map<int, int>			_cgiStdinFdToClientFd;

	inline static bool			set_nonblocking(int fd);
	void						AddingSockets(std::vector<Socket>& sockets, struct epoll_event& ev, int& epollFd);
	void						AddingSocketsConnection(Socket& socket, int epollFd);
	void						dispatchClient(int fd, unsigned int events, int epollFd);
	void						closeConnection(int fd, int epollFd);
	void						checkTimeouts(int epollFd);

public:
	EventLoop(const Server& server, const Config& cfg);
	~EventLoop();

	void	RunLoop();
};