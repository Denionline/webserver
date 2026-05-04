#include <ConfigParser.hpp>

Parser::Parser(const std::vector<Token>& tokens) : _tokens(tokens), _pos(0) {}

Parser::Parser(const Parser& copy) : _tokens(copy._tokens), _pos(copy._pos) {}

Parser::~Parser() {}

Parser& Parser::operator=(const Parser& copy)
{
	if (&copy != this)
	{
		const_cast<std::vector<Token>&>(_tokens) = copy._tokens;
		_pos = copy._pos;
	}
	return (*this);
}

const Token& Parser::peek() const
{
	return (_tokens[_pos]);
}

const Token& Parser::advance()
{
	const Token&	t = _tokens[_pos];
	if (t.type != TOKEN_EOF)
		++_pos;
	return (t);
}

const Token& Parser::expect(TokenType type, const std::string& context)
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
		throw std::runtime_error(errorMsg("expected " + wanted + " in " + context + " but got '" + peek().value + "'", peek().line));
	}
	return (advance());
}

const Token& Parser::expectWord(const std::string& value, const std::string& context)
{
	const Token&	t = expect(TOKEN_WORD, context);

	if (t.value != value)
		throw std::runtime_error(errorMsg("expected " + value + " in " + context + " but got '" + t.value + "'", t.line));
	return (t);
}

Config Parser::parse()
{
	Config	cfg;

	while (peek().type != TOKEN_EOF)
	{
		if (peek().type == TOKEN_WORD && peek().value == "server")
			cfg.servers.push_back(parseServer());
		else
			throw std::runtime_error(errorMsg("unexpected token '" + peek().value + "' at top level (expected 'server')", peek().line));
	}
	return (cfg);
}

ServerConfig Parser::parseServer()
{
	ServerConfig	srv;

	expectWord("server", "server block");
	expect(TOKEN_LBRACE, "server block");
	while (peek().type != TOKEN_RBRACE && peek().type != TOKEN_EOF)
	{
		if (peek().type != TOKEN_WORD)
			throw std::runtime_error(errorMsg("expected directive name inside server block", peek().line));

		std::string		keyword = peek().value;

		if (keyword == "listen")
			parseListenDirective(srv);
		else if (keyword == "server_name")
			parseServerNameDirective(srv);
		else if (keyword == "error_page")
			parseErrorPageDirective(srv);
		else if (keyword == "client_max_body_size")
			parseClientMaxBodySizeDirective(srv);
		else if (keyword == "location")
			srv.locations.push_back(parseLocation());
		else
			throw std::runtime_error(errorMsg("unknown server directive '" + keyword + "'", peek().line));
		expect(TOKEN_RBRACE, "server block");
		return (srv);
	}
}

LocationConfig Parser::parseLocation()
{
	LocationConfig	loc;

	expectWord("location", "location block");
	loc.path = expect(TOKEN_WORD, "location path").value;
	expect(TOKEN_LBRACE, "location block");
	while (peek().type != TOKEN_RBRACE && peek().type != TOKEN_EOF)
	{
		if (peek().type != TOKEN_WORD)
			throw std::runtime_error(errorMsg("expected directive name inside location block", peek().line));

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
		else
			throw std::runtime_error(errorMsg("unknown location directive '" + keyword + "'", peek().line));
	}
	expect(TOKEN_RBRACE, "location block");
	return (loc);
}

size_t Parser::parseSize(const std::string& s, int line) const
{
	if (s.empty())
		throw std::runtime_error(errorMsg("empty size value", line));

	char			lastChar = static_cast<char>(std::tolower(static_cast<unsigned char>(s[s.size() - 1])));
	size_t			multiplier = 1;
	std::string		digits = s;

	if (lastChar == 'k')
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
		throw std::runtime_error(errorMsg("invalid size value '" + s + "'", line));
	return (static_cast<size_t>(value) * multiplier);
}

std::string Parser::errorMsg(const std::string& msg, int line) const
{
	std::ostringstream	oss;
	oss << "[line " << line << "]" << msg;
	return (oss.str());
}

//TODO
//server directives methods
//location directives methods