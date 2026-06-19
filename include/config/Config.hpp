#ifndef CONFIG_HPP
# define CONFIG_HPP
# include <iostream>
#include <string>
# include <vector>
# include <map>

struct LocationConfig
{
	std::string							path;
	std::string							root;
	std::string							index;
	std::string							upload_dir;
	bool								autoindex;
	std::vector<std::string>			methods;
	std::map<int, std::string>			redirect;
	std::map<std::string, std::string>	cgi_extensions;
	size_t								client_max_body_size;

	LocationConfig() : autoindex(false), client_max_body_size(0) {}
};

struct ServerConfig
{
	std::string						host;
	int								port;
	std::string						server_name;
	std::string						root;
	size_t							client_max_body_size;
	std::map<int, std::string>		error_pages;
	std::vector<LocationConfig>		locations;

	ServerConfig() : host("0.0.0.0"), port(80), client_max_body_size(0) {}
};

struct Config
{
	std::vector<ServerConfig>	servers;
};

#endif