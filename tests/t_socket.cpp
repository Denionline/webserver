#include "Server.hpp"

#include <cerrno>
#include <cstring>
#include <iostream>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int	main()
{
	try
	{
		ServerConfig	c;

		c.host = "127.0.0.1";
		c.port = 9000;

		Socket	server(c);

		sockaddr_in	address = {};
		socklen_t	address_len = sizeof(address);

		if (getsockname(server._fd, reinterpret_cast<sockaddr*>(&address), &address_len) < 0)
			throw std::runtime_error("failed to read the bound port");

		int	client_fd = server._fd;

		pollfd	poll_item;
		poll_item.fd = server._fd;
		poll_item.events = POLLIN;
		poll_item.revents = 0;

		int	poll_result = poll(&poll_item, 1, 1000);
		if (poll_result < 0)
			throw std::runtime_error(std::string("poll failed: ") + std::strerror(errno));
		if (poll_result == 0)
			throw std::runtime_error("timed out waiting for an incoming connection");
		if ((poll_item.revents & POLLIN) == 0)
			throw std::runtime_error("poll reported an unexpected socket state");

		int	accepted_fd = accept(server._fd, 0, 0);
		if (accepted_fd < 0)
			throw std::runtime_error(std::string("accept failed: ") + std::strerror(errno));

		close(accepted_fd);
		close(client_fd);
		std::cout << "socket smoke test passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << "socket smoke test failed: " << error.what() << '\n';
		return (1);
	}
	return (0);
}