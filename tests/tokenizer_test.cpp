#include <ConfigTokenizer.hpp>
#include <fstream>
#include <sstream>

static void printTokens(const std::vector<Token>& tokens)
{
	std::cout << "=== TOKEN STREAM ===" << std::endl;
	for (size_t i = 0; i < tokens.size(); ++i)
	{
		const Token&	t = tokens[i];

		std::cout << "  line " << t.line << "  ";
		switch (t.type)
		{
			case TOKEN_WORD:
				std::cout << "WORD       '" << t.value << "'";
				break ;
			case TOKEN_LBRACE:
				std::cout << "LBRACE     '{'";
				break ;
			case TOKEN_RBRACE:
				std::cout << "RBRACE     '}'";
				break ;
			case TOKEN_SEMICOLON:
				std::cout << "SEMICOLON  ';'";
				break ;
			case TOKEN_EOF:
				std::cout << "EOF";
				break ;
		}
		std::cout << std::endl;
	}
	std::cout << std::endl;
}

int tokenizerTest(char* conf)
{
	std::string			source;
	std::ifstream		file(conf);
	std::ostringstream	buf;
	
	if (!file.is_open())
	{
		std::cerr << "Error: cannot open '" << conf << "'" << std::endl;
		return (1);
	}

	buf << file.rdbuf();
	source = buf.str();

	try
	{
		ConfigTokenizer		tokenizer(source);
		std::vector<Token>	tokens = tokenizer.tokenize();
		printTokens(tokens);
	}
	catch(const std::exception& e)
	{
		std::cerr << "Config error: " << e.what() << std::endl;
		return (1);
	}
	return (0);
}