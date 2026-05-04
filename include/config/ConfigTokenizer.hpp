#ifndef CONFIGTOKENIZER_HPP
# define CONFIGTOKENIZER_HPP
# include <iostream>
# include <vector>
# include <exception>

enum TokenType
{
	TOKEN_WORD,
	TOKEN_LBRACE,
	TOKEN_RBRACE,
	TOKEN_SEMICOLON,
	TOKEN_EOF
};

struct Token
{
	TokenType		type;
	std::string		value;
	int				line;

	Token(TokenType t, const std::string& v, int l) : type(t), value(v), line(l) {}
};

class ConfigTokenizer
{
	private:
		const std::string&	_src;
		size_t				_pos;
		int					_line;

		char				peek() const;
		char				advance();
		void				skipJunk();
		Token				readWord();

	public:
							ConfigTokenizer(const std::string& source);
							ConfigTokenizer(const ConfigTokenizer& copy);
							~ConfigTokenizer();
		ConfigTokenizer&			operator=(const ConfigTokenizer& copy);
		std::vector<Token>	tokenize();
};

#endif