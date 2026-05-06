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
void runServer(int serverFd, size_t srvIdx) {
	std::vector<struct pollfd> fds;

	// Add the server socket as the first entry
	struct pollfd			serverPollFd;
	serverPollFd.fd			= serverFd;
	serverPollFd.events		= POLLIN;  // notify when ready to read (new connection)
	serverPollFd.revents	= 0;
	fds.push_back(serverPollFd);

	std::cout << "Server #" << srvIdx << " is running, waiting for connections..." << std::endl;
	while (true) {
		int ready = poll(fds.data(), fds.size(), -1); // -1 = wait forever
		if (ready < 0) {
			std::cerr	<< "poll() failed. Server #"
						<< srvIdx
						<< " is shutting down."
						<< std::endl;
			break ;
		}

		// Check if the server socket has a new incoming connection
		if (fds[0].revents & POLLIN) {
			sockaddr_in clientAddr;
			socklen_t   clientLen = sizeof(clientAddr);

			int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);
			if (clientFd < 0) {
				std::cerr	<< "accept() failed. Server #"
							<< srvIdx
							<< " is shutting down."
							<< std::endl;
				break ;
			}

			// Print info about the new client
			std::cout	<< "New client connected to server #"
						<< srvIdx
						<< " :"
						<< inet_ntoa(clientAddr.sin_addr)
						<< ":" << ntohs(clientAddr.sin_port)
						<< " (fd=" << clientFd << ")"
						<< std::endl;

			// Add the new client to the poll list
			struct pollfd			clientPollFd;
			clientPollFd.fd			= clientFd;
			clientPollFd.events 	= POLLIN;
			clientPollFd.revents	= 0;
			fds.push_back(clientPollFd);
		}
	}
}

Config configTest(char* conf)
{
	Config				result = {};
	std::string			source;
	std::ifstream		file(conf);
	std::ostringstream	buf;

	if (!conf)
	{
		std::cerr << "Error: no config file" << std::endl;
	}
	if (!file.is_open())
	{
		std::cerr << "Error: cannot open '" << conf << "'" << std::endl;
	}

	buf << file.rdbuf();
	source = buf.str();

	try
	{
		ConfigTokenizer		tokenizer(source);
		std::vector<Token>	tokens = tokenizer.tokenize();

		ConfigParser		parser(tokens);
		result = parser.parse();

		ConfigValidator		validator(result);
		validator.validate();
	}
	catch(const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
	}
	return (result);
}

int	main( int argc , char *argv[] ) {
	(--argc, ++argv);

	Config	config = configTest(*argv);
	
	Config				config = configTest(*argv);
	ConfigValidator		validator(config);

	try {
		validator.validate();

		EventLoop loop(server);
		loop.RunLoop();
		Server				server(config.servers);
		size_t				so = 0;
		std::vector<pid_t>	pids;

		for (std::vector<Socket>::const_iterator it = server.m_sockets.begin(); it != server.m_sockets.end(); ++it)
		{
			pid_t	pid = fork();

			if (pid == 0)
			{
				runServer(server.m_sockets[so].m_fd, so);
				break ;
			}
			pids.push_back(pid);
			++so;
		}
		for (std::vector<pid_t>::const_iterator pi = pids.begin(); pi != pids.end(); ++pi)
			waitpid(*pi, NULL, 0);
	}
	catch(const std::exception& e) {
		return (1);
	}

	return (0);
}