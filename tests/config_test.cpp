#include <ConfigParser.hpp>
#include <ConfigValidator.hpp>
#include <fstream>

// static void printTokens(const std::vector<Token>& tokens)
// {
// 	std::cout << "=== TOKEN STREAM ===" << std::endl;
// 	for (size_t i = 0; i < tokens.size(); ++i)
// 	{
// 		const Token&	t = tokens[i];

// 		std::cout << "  line " << t.line << "  ";
// 		switch (t.type)
// 		{
// 			case TOKEN_WORD:
// 				std::cout << "WORD       '" << t.value << "'";
// 				break ;
// 			case TOKEN_LBRACE:
// 				std::cout << "LBRACE     '{'";
// 				break ;
// 			case TOKEN_RBRACE:
// 				std::cout << "RBRACE     '}'";
// 				break ;
// 			case TOKEN_SEMICOLON:
// 				std::cout << "SEMICOLON  ';'";
// 				break ;
// 			case TOKEN_EOF:
// 				std::cout << "EOF";
// 				break ;
// 		}
// 		std::cout << std::endl;
// 	}
// 	std::cout << std::endl;
// }

static void printConfig(const Config& cfg, const char* conf)
{
	std::cout << "=== CONFIG FILE " << conf << " ===" << std::endl;
	for (size_t si = 0; si < cfg.servers.size(); ++si)
	{
		const ServerConfig&		srv = cfg.servers[si];

		std::cout << "Server #" << si << std::endl;
		std::cout << "  host             : " << srv.host << std::endl;
		std::cout << "  port             : " << srv.port << std::endl;
		std::cout << "  server_name      : " << srv.server_name << std::endl;
		std::cout << "  max_body_size    : " << srv.client_max_body_size << std::endl;

		std::map<int, std::string>::const_iterator	ep;
		
		for (ep = srv.error_pages.begin(); ep != srv.error_pages.end(); ++ep)
			std::cout << "  error_page " << ep->first << "   : " << ep->second << std::endl;
		for (size_t li = 0; li < srv.locations.size(); ++li)
		{
			const LocationConfig&	loc = srv.locations[li];

			std::cout << "  Location '" << loc.path << "'" << std::endl;
			if (!loc.root.empty())
				std::cout << "    root          : " << loc.root << std::endl;
			if (!loc.index.empty())
				std::cout << "    index         : " << loc.index << std::endl;

			std::map<int, std::string>::const_iterator	re;

			for (re = loc.redirect.begin(); re != loc.redirect.end(); ++re)
				std::cout << "    redirect " << re->first << "  : " << re->second << std::endl;
			if (!loc.upload_dir.empty())
				std::cout << "    upload_dir    : " << loc.upload_dir << std::endl;
			std::cout << "    autoindex     : ";
			if (loc.autoindex)
				std::cout << "on" << std::endl;
			else
				std::cout << "off" << std::endl;
			if (!loc.methods.empty())
			{
				std::cout << "    methods       :";
				for (size_t m = 0; m < loc.methods.size(); ++m)
					std::cout << " " << loc.methods[m];
				std::cout << std::endl;
			}

			std::map<std::string, std::string>::const_iterator	ci;

			for (ci = loc.cgi_extensions.begin(); ci != loc.cgi_extensions.end(); ++ci)
				std::cout << "    cgi     " << ci->first << "  ->  " << ci->second << std::endl;
		}
	}
}

static void configTest(const char* conf)
{
	std::string			source;
	std::ifstream		file(conf);
	std::ostringstream	buf;

	if (!conf)
	{
		std::cerr << "Error: no config file" << std::endl;
		return ;
	}
	if (!file.is_open())
	{
		std::cerr << "Error: cannot open '" << conf << "'" << std::endl;
		return ;
	}

	buf << file.rdbuf();
	source = buf.str();

	try
	{
		ConfigTokenizer		tokenizer(source);
		std::vector<Token>	tokens = tokenizer.tokenize();
		// printTokens(tokens);

		ConfigParser		parser(tokens);
		Config				cfg = parser.parse();
		printConfig(cfg, conf);

		ConfigValidator		validator(cfg);
		validator.validate();
		std::cout << "=== VALID CONFIGURATION FILE ===" << std::endl;
		std::cout << "'" << conf << "' is a valid configuration file" << std::endl;
		std::cout << std::endl;
	}
	catch(const std::exception& e)
	{
		std::cerr << "=== INVALID CONFIGURATION FILE ===" << std::endl;
		std::cerr << e.what() << std::endl;
		std::cout << std::endl;
	}
}

int main(int argc, char* argv[])
{
	for (int i = 1; i < argc; ++i)
		configTest(argv[i]);
	return (0);
}