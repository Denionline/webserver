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

	(void)argc;
	
	Config				config = configTest(*argv);
	ConfigValidator		validator(config);

	try {
		validator.validate();

		Server		server(config.servers);
		EventLoop	loop(server);
		loop.RunLoop();
	}
	catch(const std::exception& e) {
		return (1);
	}

	return (0);
}