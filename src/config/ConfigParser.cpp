#include "ConfigTokenizer.hpp"
#include <ConfigParser.hpp>

ConfigParser::ConfigParser(const std::vector<Token>& tokens) : _tokens(tokens), _pos(0) {}

ConfigParser::ConfigParser(const ConfigParser& copy) : _tokens(copy._tokens), _pos(copy._pos) {}

ConfigParser::~ConfigParser() {}

ConfigParser& ConfigParser::operator=(const ConfigParser& copy)
{
	if (&copy != this)
	{
		const_cast<std::vector<Token>&>(_tokens) = copy._tokens;
		_pos = copy._pos;
	}
	return (*this);
}

const Token& ConfigParser::peek() const
{
	return (_tokens[_pos]);
}

const Token& ConfigParser::advance()
{
	const Token&	t = _tokens[_pos];
	if (t.type != TOKEN_EOF)
		++_pos;
	return (t);
}

const Token& ConfigParser::expect(TokenType type, const std::string& context)
{
	if (peek().type != type)
	{
		std::string		wanted;

		switch (type)
		{
			case TOKEN_LBRACE:
				wanted = "'{'";
				break ;
			case TOKEN_RBRACE:
				wanted = "'}'";
				break ;
			case TOKEN_SEMICOLON:
				wanted = "';'";
				break ;
			case TOKEN_WORD:
				wanted = "a word";
				break ;
			case TOKEN_EOF:
				wanted = "end-of-file";
				break ;
		}
		throw ConfigException(errorMsg("expected " + wanted + " in " + context + " but got '" + peek().value + "'", peek().line));
	}
	return (advance());
}

const Token& ConfigParser::expectWord(const std::string& value, const std::string& context)
{
	const Token&	t = expect(TOKEN_WORD, context);

	if (t.value != value)
		throw ConfigException(errorMsg("expected " + value + " in " + context + " but got '" + t.value + "'", t.line));
	return (t);
}

Config ConfigParser::parse()
{
	Config	cfg;

	while (peek().type != TOKEN_EOF)
	{
		if (peek().type == TOKEN_WORD && peek().value == "server")
			cfg.servers.push_back(parseServer());
		else
			throw ConfigException(errorMsg("unexpected token '" + peek().value + "' at top level (expected 'server')", peek().line));
	}
	return (cfg);
}

ServerConfig ConfigParser::parseServer()
{
	ServerConfig	srv;

	expectWord("server", "server block");
	expect(TOKEN_LBRACE, "server block");
	while (peek().type != TOKEN_RBRACE && peek().type != TOKEN_EOF)
	{
		if (peek().type != TOKEN_WORD)
			throw ConfigException(errorMsg("expected directive name inside server block", peek().line));

		std::string		keyword = peek().value;

		if (keyword == "listen")
			parseListenDirective(srv);
		else if (keyword == "server_name")
			parseServerNameDirective(srv);
		else if (keyword == "error_page")
			parseErrorPageDirective(srv);
		else if (keyword == "client_max_body_size")
			parseClientMaxBodySizeDirective(srv);
		else if (keyword == "root")
			parseRootDirective(srv);
		else if (keyword == "location")
			srv.locations.push_back(parseLocation());
		else
			throw ConfigException(errorMsg("unknown server directive '" + keyword + "'", peek().line));
	}
	expect(TOKEN_RBRACE, "server block");
	if (!srv.root.empty())
	{
		for (size_t i = 0; i < srv.locations.size(); ++i)
		{
			if (srv.locations[i].root.empty() && srv.locations[i].redirect.empty())
				srv.locations[i].root = srv.root;
		}
	}
	return (srv);
}

LocationConfig ConfigParser::parseLocation()
{
	LocationConfig	loc;

	expectWord("location", "location block");
	loc.path = expect(TOKEN_WORD, "location path").value;
	expect(TOKEN_LBRACE, "location block");
	while (peek().type != TOKEN_RBRACE && peek().type != TOKEN_EOF)
	{
		if (peek().type != TOKEN_WORD)
			throw ConfigException(errorMsg("expected directive name inside location block", peek().line));

		std::string keyword = peek().value;

		if (keyword == "root")
			parseRootDirective(loc);
		else if (keyword == "index")
			parseIndexDirective(loc);
		else if (keyword == "methods")
			parseMethodsDirective(loc);
		else if (keyword == "autoindex")
			parseAutoindexDirective(loc);
		else if (keyword == "return")
			parseReturnDirective(loc);
		else if (keyword == "upload_dir")
			parseUploadDirDirective(loc);
		else if (keyword == "cgi")
			parseCgiDirective(loc);
		else if (keyword == "client_max_body_size")
			parseClientMaxBodySizeDirective(loc);
		else
			throw ConfigException(errorMsg("unknown location directive '" + keyword + "'", peek().line));
	}
	expect(TOKEN_RBRACE, "location block");
	return (loc);
}

size_t ConfigParser::parseSize(const std::string& s, int line) const
{
	if (s.empty())
		throw ConfigException(errorMsg("empty size value", line));

	char			lastChar = static_cast<char>(std::tolower(static_cast<unsigned char>(s[s.size() - 1])));
	size_t			multiplier = 1;
	std::string		digits = s;

	if (lastChar == 'b')
	{
		multiplier = 1;
		digits = s.substr(0, s.size() - 1);
	}
	else if (lastChar == 'k')
	{
		multiplier = 1024;
		digits = s.substr(0, s.size() - 1);
	}
	else if (lastChar == 'm')
	{
		multiplier = 1024 * 1024;
		digits = s.substr(0, s.size() - 1);
	}
	else if (lastChar == 'g')
	{
		multiplier = 1024 * 1024 * 1024;
		digits = s.substr(0, s.size() - 1);
	}

	char*			end;
	unsigned long	value = std::strtoul(digits.c_str(), &end, 10);

	if (*end != '\0')
		throw ConfigException(errorMsg("invalid size value '" + s + "'", line));
	return (static_cast<size_t>(value) * multiplier);
}

std::string ConfigParser::errorMsg(const std::string& msg, int line) const
{
	std::ostringstream	oss;
	oss << "[line " << line << "] " << msg;
	return (oss.str());
}

void ConfigParser::parseListenDirective(ServerConfig& srv)
{
	advance();

	const Token&	val = expect(TOKEN_WORD, "listen directive");
	std::string		raw = val.value;
	size_t			colon = raw.find(':');

	if (colon != std::string::npos)
	{
		srv.host = raw.substr(0, colon);
		raw = raw.substr(colon + 1);
	}

	char*			end;
	long			port = std::strtol(raw.c_str(), &end, 10);

	if (*end != '\0' || port <= 0 || port > 65535)
		throw ConfigException(errorMsg("invalid port value '" + raw + "'", val.line));
	srv.port = static_cast<int>(port);
	expect(TOKEN_SEMICOLON, "listen directive");
}

void ConfigParser::parseServerNameDirective(ServerConfig& srv)
{
	advance();
	srv.server_name = expect(TOKEN_WORD, "server_name directive").value;
	expect(TOKEN_SEMICOLON, "server_name directive");
}

void ConfigParser::parseErrorPageDirective(ServerConfig& srv)
{
	advance();

	const Token&	code = expect(TOKEN_WORD, "error_page directive");
	const Token&	path = expect(TOKEN_WORD, "error_page directive");
	char*			end;
	long			status = std::strtol(code.value.c_str(), &end, 10);

	if (*end != '\0' || status < 100 || status > 599)
		throw ConfigException(errorMsg("invalid HTTP status code '" + code.value + "'", code.line));
	srv.error_pages[static_cast<int>(status)] = path.value;
	expect(TOKEN_SEMICOLON, "error_page directive");
}

void ConfigParser::parseClientMaxBodySizeDirective(ServerConfig& srv)
{
	advance();

	const Token&	val = expect(TOKEN_WORD, "client_max_body_size directive");
	srv.client_max_body_size = parseSize(val.value, val.line);
	expect(TOKEN_SEMICOLON, "client_max_body_size directive");
}

void ConfigParser::parseRootDirective(ServerConfig& srv)
{
	advance();
	srv.root = expect(TOKEN_WORD, "root directive").value;
	expect(TOKEN_SEMICOLON, "root directive");
}

void ConfigParser::parseRootDirective(LocationConfig& loc)
{
	advance();
	loc.root = expect(TOKEN_WORD, "root directive").value;
	expect(TOKEN_SEMICOLON, "root directive");
}

void ConfigParser::parseIndexDirective(LocationConfig& loc)
{
	advance();
	loc.index = expect(TOKEN_WORD, "index directive").value;
	expect(TOKEN_SEMICOLON, "index directive");
}

void ConfigParser::parseMethodsDirective(LocationConfig& loc)
{
	advance();
	if (peek().type != TOKEN_WORD)
		throw ConfigException(errorMsg("expected at least one HTTP method after 'methods'", peek().line));
	while (peek().type == TOKEN_WORD)
		loc.methods.push_back(advance().value);
	expect(TOKEN_SEMICOLON, "methods directive");
}

void ConfigParser::parseAutoindexDirective(LocationConfig& loc)
{
	advance();

	const Token&	val = expect(TOKEN_WORD, "autoindex directive");

	if (val.value == "on")
		loc.autoindex = true;
	else if (val.value == "off")
		loc.autoindex = false;
	else
		throw ConfigException(errorMsg("autoindex value must be 'on' or 'off', got '" + val.value + "'", val.line));
	expect(TOKEN_SEMICOLON, "autoindex directive");
}

void ConfigParser::parseReturnDirective(LocationConfig& loc)
{
	advance();

	const Token&	code = expect(TOKEN_WORD, "return directive");
	const Token&	path = expect(TOKEN_WORD, "return directive");
	char*			end;
	long			status = std::strtol(code.value.c_str(), &end, 10);

	if (*end != '\0' || status < 100 || status > 599)
		throw ConfigException(errorMsg("invalid HTTP status code '" + code.value + "'", code.line));
	loc.redirect[static_cast<int>(status)] = path.value;
	expect(TOKEN_SEMICOLON, "return directive");
}

void ConfigParser::parseClientMaxBodySizeDirective(LocationConfig& loc)
{
	advance();

	const Token&	val = expect(TOKEN_WORD, "client_max_body_size directive");
	loc.client_max_body_size = parseSize(val.value, val.line);
	expect(TOKEN_SEMICOLON, "client_max_body_size directive");
}

void ConfigParser::parseUploadDirDirective(LocationConfig& loc)
{
	advance();
	loc.upload_dir = expect(TOKEN_WORD, "upload_dir directive").value;
	expect(TOKEN_SEMICOLON, "upload_dir directive");
}

void ConfigParser::parseCgiDirective(LocationConfig& loc)
{
	advance();

	const Token&	ext = expect(TOKEN_WORD, "cgi directive");
	const Token&	path = expect(TOKEN_WORD, "cgi directive");

	loc.cgi_extensions[ext.value] = path.value;
	expect(TOKEN_SEMICOLON, "cgi directive");
}