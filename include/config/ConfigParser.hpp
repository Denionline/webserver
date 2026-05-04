#ifndef CONFIGPARSER_HPP
# define CONFIGPARSER_HPP
# include <Config.hpp>
# include <ConfigTokenizer.hpp>
# include <sstream>
# include <cstdlib>
# include <cctype>

class Parser
{
	private:
		const std::vector<Token>&	_tokens;
		size_t						_pos;

		const Token&				peek() const;
		const Token&				advance();
		const Token&				expect(TokenType type, const std::string& context);
		const Token&				expectWord(const std::string& value, const std::string& context);

		ServerConfig				parseServer();
		LocationConfig				parseLocation();

		size_t						parseSize(const std::string& s, int line) const;

		void						parseListenDirective(ServerConfig& srv);
		void						parseServerNameDirective(ServerConfig& srv);
		void						parseErrorPageDirective(ServerConfig& srv);
		void						parseClientMaxBodySizeDirective(ServerConfig& srv);

		void						parseRootDirective(LocationConfig& loc);
		void						parseIndexDirective(LocationConfig& loc);
		void						parseMethodsDirective(LocationConfig& loc);
		void						parseAutoindexDirective(LocationConfig& loc);
		void						parseReturnDirective(LocationConfig& loc);
		void						parseUploadDirDirective(LocationConfig& loc);
		void						parseCgiDirective(LocationConfig& loc);

		std::string					errorMsg(const std::string& msg, int line) const;

	public:
									Parser(const std::vector<Token>& tokens);
									Parser(const Parser& copy);
									~Parser();
		Parser&						operator=(const Parser& copy);
		Config						parse();
};

#endif