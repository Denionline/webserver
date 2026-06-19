#include "Server.hpp"
#include "EventLoop.hpp"
#include <ConfigParser.hpp>
#include <ConfigValidator.hpp>

#include <fstream>
#include <poll.h>
#include <vector>
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/epoll.h>

int	main( int argc , char *argv[] ) {


	(--argc, ++argv);

	try {
		Config		config = ConfigValidator::setup(*argv);
		Server		server(config.servers);
		EventLoop	loop(server, config);

		loop.RunLoop();
	}
	catch(const std::exception& e) {
		std::cerr << e.what() << '\n';
		return (1);
	}


	return (0);
}