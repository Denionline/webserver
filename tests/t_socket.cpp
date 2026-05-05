#include "Server.hpp"
#include "EventLoop.hpp"
#include <ConfigParser.hpp>

#include <fstream>
#include <poll.h>
#include <vector>
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <sys/epoll.h>

Config configTest(char* conf)
{
	Config					result = {};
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
		return (result);
	}
	catch(const std::exception& e)
	{
		std::cerr << "Config error: " << e.what() << std::endl;
	}
	return (result);
}

int	main( int argc , char *argv[] ) {
	(--argc, ++argv);

	Config	config = configTest(*argv);

	try {
		Server	server(config.servers);

		for (size_t i = 0; i < config.servers.size(); i++)
		{
			EventLoop(server);
		}
	}
	catch(const std::exception& e) {
		std::cerr << e.what() << '\n';
	}


	return (0);
}