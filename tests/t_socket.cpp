#include "Server.hpp"
#include "EventLoop.hpp"
#include <ConfigParser.hpp>
#include <ConfigValidator.hpp>

#include <fstream>
#include <poll.h>
#include <vector>
#include <iostream>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/epoll.h>

int	main( int argc , char *argv[] ) {
	(--argc, ++argv);

	Config				config = ConfigValidator::setup(*argv);

	try {
		Server		server(config.servers);
		EventLoop	loop(server);

		loop.RunLoop();
	}
	catch(const std::exception& e) {
		return (1);
	}

	return (0);
}