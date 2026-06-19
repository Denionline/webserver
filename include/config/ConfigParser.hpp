#ifndef CONFIGPARSER_HPP
# define CONFIGPARSER_HPP
# include <Config.hpp>
# include <ConfigTokenizer.hpp>
# include <Error.hpp>
# include <sstream>
# include <cstdlib>
# include <cctype>

class ConfigParser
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
		void						parseRootDirective(ServerConfig& srv);

		void						parseRootDirective(LocationConfig& loc);
		void						parseIndexDirective(LocationConfig& loc);
		void						parseMethodsDirective(LocationConfig& loc);
		void						parseAutoindexDirective(LocationConfig& loc);
		void						parseReturnDirective(LocationConfig& loc);
		void						parseUploadDirDirective(LocationConfig& loc);
		void						parseCgiDirective(LocationConfig& loc);
		void						parseClientMaxBodySizeDirective(LocationConfig& loc);

		std::string					errorMsg(const std::string& msg, int line) const;

	public:
									ConfigParser(const std::vector<Token>& tokens);
									ConfigParser(const ConfigParser& copy);
									~ConfigParser();
		ConfigParser&				operator=(const ConfigParser& copy);
		Config						parse();
};

#endif