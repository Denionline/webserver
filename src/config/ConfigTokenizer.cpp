#include "../../include/config/ConfigTokenizer.hpp"

static bool isWhitespace(char c)
{
	return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
}

static bool isStructural(char c)
{
	return (c == '{' || c == '}' || c == ';' || c == '#');
}

ConfigTokenizer::ConfigTokenizer(const std::string& source) : _src(source), _pos(0), _line(1) {}

ConfigTokenizer::ConfigTokenizer(const ConfigTokenizer& copy) : _src(copy._src), _pos(copy._pos), _line(copy._line) {}

ConfigTokenizer::~ConfigTokenizer() {}

ConfigTokenizer& ConfigTokenizer::operator=(const ConfigTokenizer& copy)
{
	if (&copy != this)
	{
		const_cast<std::string&>(_src) = copy._src;
		_pos = copy._pos;
		_line = copy._line;
	}
	return (*this);
}

char ConfigTokenizer::peek() const
{
	if (_pos >= _src.size())
		return ('\0');
	return (_src[_pos]);
}

char ConfigTokenizer::advance()
{
	char	c = _src[_pos++];

	if (c == '\n')
		++_line;
	return (c);
}

void ConfigTokenizer::skipJunk()
{
	while (_pos < _src.size())
	{
		char	c = peek();

		if (isWhitespace(c))
			advance();
		else if (c == '#')
			while (_pos < _src.size() && peek() != '\n')
				advance();
		else
			break ;
	}
}

Token ConfigTokenizer::readWord()
{
	int				startLine = _line;
	std::string		word;

	while (_pos < _src.size() && !isWhitespace(peek()) && !isStructural(peek()))
		word += advance();
	return (Token(TOKEN_WORD, word, startLine));
}

std::vector<Token> ConfigTokenizer::tokenize()
{
	std::vector<Token>	tokens;

	while (true)
	{
		skipJunk();

		char	c = peek();

		if (c == '\0')
		{
			tokens.push_back(Token(TOKEN_EOF, "", _line));
			break ;
		}
		if (c == '{')
		{
			tokens.push_back(Token(TOKEN_LBRACE, "{", _line));
			advance();
		}
		else if (c == '}')
		{
			tokens.push_back(Token(TOKEN_LBRACE, "}", _line));
			advance();
		}
		else if (c == ';')
		{
			tokens.push_back(Token(TOKEN_SEMICOLON, ";", _line));
			advance();
		}
		else
			tokens.push_back(readWord());
	}
	return (tokens);
}