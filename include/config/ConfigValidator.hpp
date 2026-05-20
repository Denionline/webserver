#ifndef CONFIGVALIDATOR_HPP
# define CONFIGVALIDATOR_HPP
# include <Config.hpp>
# include <ConfigTokenizer.hpp>
# include <ConfigParser.hpp>
# include <Error.hpp>
# include <set>
# include <fstream>
# include <sstream>
# include <cstdlib>
# include <cctype>

class ConfigValidator
{
	private:
		const Config&		_cfg;

		void				checkAtLeastOneServer() const;
		void				validateServer(const ServerConfig& srv, size_t idx) const;
		void				checkHost(const std::string& host, const std::string& ctx) const;
		void				checkPort(int port, const std::string& ctx) const;
		void				checkMaxBodySize(size_t size, const std::string& ctx) const;
		void				checkErrorPages(const std::map<int, std::string>& pages, const std::string& ctx) const;
		void				checkServerRoot(const ServerConfig& srv, const std::string& ctx) const;
		void				checkAtLeastOneLocation(const ServerConfig& srv, const std::string& ctx) const;
		void				checkNoDuplicateLocations(const ServerConfig& srv, const std::string& ctx) const;

		void				validateLocation(const LocationConfig& loc, const std::string& ctx) const;
		void				checkLocationPath(const std::string& path, const std::string& ctx) const;
		void				checkRedirectXorContent(const LocationConfig& loc, const std::string& ctx) const;
		void				checkRoot(const std::string& root, const std::string& ctx) const;
		void				checkMethods(const std::vector<std::string>& methods, const std::string& ctx) const;
		void				checkAutoindexVsIndex(const LocationConfig& loc, const std::string& ctx) const;
		void				checkUploadDir(const LocationConfig& loc, const std::string& ctx) const;
		void				checkUploadDirPath(const std::string& path, const std::string& ctx) const;
		void				checkCgiExtensions(const std::map<std::string, std::string>& cgi, const std::string& ctx) const;

		std::string			srvCtx(size_t idx) const;
		std::string			locCtx(size_t srvIdx, const std::string& path) const;

		static bool			allOf(const std::string& s, const std::string& chars);
		static bool			startsWith(const std::string& s, const std::string& prefix);
		static bool			isValidMethod(const std::string& m);

	public:
							ConfigValidator(const Config& cfg);
							ConfigValidator(const ConfigValidator& copy);
							~ConfigValidator();
		ConfigValidator&	operator=(const ConfigValidator& copy);
		void				validate() const;

		static Config		setup(const char* conf);
};

#endif