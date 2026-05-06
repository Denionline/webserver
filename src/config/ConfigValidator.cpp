#include <ConfigValidator.hpp>

ConfigValidator::ConfigValidator(const Config& cfg) : _cfg(cfg) {}

ConfigValidator::ConfigValidator(const ConfigValidator& copy) : _cfg(copy._cfg) {}

ConfigValidator::~ConfigValidator() {}

ConfigValidator& ConfigValidator::operator=(const ConfigValidator& copy)
{
	if (&copy != this)
		const_cast<Config&>(_cfg) = copy._cfg;
	return (*this);
}

std::string ConfigValidator::srvCtx(size_t idx) const
{
	std::ostringstream	oss;

	oss << "server #" << idx;
	return (oss.str());
}

std::string ConfigValidator::locCtx(size_t srvIdx, const std::string& path) const
{
	std::ostringstream	oss;

	oss << "server #" << srvIdx << ", location '" << path << "'";
	return (oss.str());
}

bool ConfigValidator::allOf(const std::string& s, const std::string& chars)
{
	for (size_t i = 0; i < s.size(); ++i)
		if (chars.find(s[i]) == std::string::npos)
			return (false);
	return (true);
}

bool ConfigValidator::startsWith(const std::string& s, const std::string& prefix)
{
	return (s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0);
}

bool ConfigValidator::isValidMethod(const std::string& m)
{
	return (m == "GET" || m == "POST" || m == "DELETE");
}

void ConfigValidator::validate() const
{
	checkAtLeastOneServer();
	checkNoDuplicateListeners();
	for (size_t i = 0; i < _cfg.servers.size(); ++i)
		validateServer(_cfg.servers[i], i);
}

void ConfigValidator::checkAtLeastOneServer() const
{
	if (_cfg.servers.empty())
		throw ConfigException("config contains no server blocks");
}

void ConfigValidator::checkNoDuplicateListeners() const
{
	std::set<std::string>	seen;

	for (size_t i = 0; i < _cfg.servers.size(); ++i)
	{
		const ServerConfig&		srv = _cfg.servers[i];
		std::ostringstream		key;

		key << srv.host << ":" << srv.port;

		std::string				k = key.str();

		if (seen.count(k))
			throw ConfigException(srvCtx(i) + ": duplicate listener '" + k + "' (already used by a previous server block)");
		seen.insert(k);
	}
}

void ConfigValidator::validateServer(const ServerConfig& srv, size_t idx) const
{
	std::string		ctx = srvCtx(idx);

	checkHost(srv.host, ctx);
	checkPort(srv.port, ctx);
	checkMaxBodySize(srv.client_max_body_size, ctx);
	checkErrorPages(srv.error_pages, ctx);
	checkAtLeastOneLocation(srv, ctx);
	checkNoDuplicateLocations(srv, ctx);
	for (size_t li = 0; li < srv.locations.size(); ++li)
		validateLocation(srv.locations[li], locCtx(idx, srv.locations[li].path));
}

void ConfigValidator::checkHost(const std::string& host, const std::string& ctx) const
{
	std::vector<std::string>	octets;
	std::string					current;

	for (size_t i = 0; i <= host.size(); ++i)
	{
		if (i == host.size() || host[i] == '.')
		{
			octets.push_back(current);
			current.clear();
		}
		else
			current += host[i];
	}
	if (octets.size() != 4)
		throw ConfigException(ctx + ": invalid host '" + host + "' (expected dotted-decimal IPv4, e.g. 0.0.0.0)");
	for (size_t i = 0; i < 4; ++i)
	{
		const std::string&	o = octets[i];

		if (o.empty() || !allOf(o, "0123456789"))
			throw ConfigException(ctx + ": invalid host '" + host + "' (octet " + o + " is not a number)");

		char*				end;
		long				val = std::strtol(o.c_str(), &end, 10);

		if (val < 0 || val > 255)
			throw ConfigException(ctx + ": invalid host '" + host + "' (octet " + o + " out of range 0-255)");
	}
}

void ConfigValidator::checkPort(int port, const std::string& ctx) const
{
	if (port < 1 || port > 65535)
	{
		std::ostringstream	oss;

		oss << ctx << ": port" << port << " is out of the valid range 1-65535";
		throw ConfigException(oss.str());
	}
}

void ConfigValidator::checkMaxBodySize(size_t size, const std::string& ctx) const
{
	const size_t	tenGib = static_cast<size_t>(10) * 1024 * 1024 * 1024;

	if (size > tenGib)
		throw ConfigException(ctx + ": client_max_body_size exceeds 10 GiB -- check for a unit-suffix typo");
}

void ConfigValidator::checkErrorPages(const std::map<int, std::string>& pages, const std::string& ctx) const
{
	std::map<int, std::string>::const_iterator	it;

	for (it = pages.begin(); it != pages.end(); ++it)
	{
		int					code = it->first;
		const std::string&	path = it->second;

		if (code < 400 || code > 599)
		{
			std::ostringstream	oss;

			oss << ctx << ": error_page code " << code << " is not a 4xx or 5xx status code";
			throw ConfigException(oss.str());
		}
		if (!startsWith(path, "/"))
			throw ConfigException(ctx + ": error_page path '" + path + "' must be an absolute path starting with '/'");
	}
}

void ConfigValidator::checkAtLeastOneLocation(const ServerConfig& srv, const std::string& ctx) const
{
	if (srv.locations.empty())
		throw ConfigException(ctx + ": server has no location blocks");
}

void ConfigValidator::checkNoDuplicateLocations(const ServerConfig& srv, const std::string& ctx) const
{
	std::set<std::string>	seen;

	for (size_t i = 0; i < srv.locations.size(); ++i)
	{
		const std::string&	path = srv.locations[i].path;

		if (seen.count(path))
			throw ConfigException(ctx + ": duplicate location path '" + path + "'");
		seen.insert(path);
	}
}

void ConfigValidator::validateLocation(const LocationConfig& loc, const std::string& ctx) const
{
	checkLocationPath(loc.path, ctx);
	checkRedirectXorContent(loc, ctx);
	if (!loc.redirect.empty())
		return ;
	checkRoot(loc.root, ctx);
	checkMethods(loc.methods, ctx);
	checkAutoindexVsIndex(loc, ctx);
	checkUploadDir(loc, ctx);
	checkUploadDirPath(loc.upload_dir, ctx);
	checkCgiExtensions(loc.cgi_extensions, ctx);
}

void ConfigValidator::checkLocationPath(const std::string& path, const std::string& ctx) const
{
	if (!startsWith(path, "/"))
		throw ConfigException(ctx + ": location path '" + path + "' must start with '/'");
}

void ConfigValidator::checkRedirectXorContent(const LocationConfig& loc, const std::string& ctx) const
{
	if (!loc.redirect.empty())
	{
		if (!loc.root.empty())
			throw ConfigException(ctx + ": 'root' cannot be combined with 'return' (redirect)");
		if (!loc.index.empty())
			throw ConfigException(ctx + ": 'index' cannot be combined with 'return' (redirect)");
		if (!loc.methods.empty())
			throw ConfigException(ctx + ": 'methods' cannot be combined with 'return' (redirect)");
		if (!loc.upload_dir.empty())
			throw ConfigException(ctx + ": 'upload_dir' cannot be combined with 'return' (redirect)");
		if (!loc.cgi_extensions.empty())
			throw ConfigException(ctx + ": 'cgi' cannot be combined with 'return' (redirect)");
	}
	else
		if (loc.root.empty())
			throw ConfigException(ctx + ": non-redirect location must define 'root'");
}

void ConfigValidator::checkRoot(const std::string& root, const std::string& ctx) const
{
	if (root.empty())
		return ;
	if (!startsWith(root, "/"))
		throw ConfigException(ctx + ": 'root' path '" + root + "' must be an absolute path starting with '/'");
}

void ConfigValidator::checkMethods(const std::vector<std::string>& methods, const std::string& ctx) const
{
	if (methods.empty())
		throw ConfigException(ctx + ": location has no 'methods' defined -- at least one of GET, POST, DELETE is required");

	std::set<std::string>	seen;

	for (size_t i = 0; i < methods.size(); ++i)
	{
		const std::string&	m = methods[i];

		if (!isValidMethod(m))
			throw ConfigException(ctx + ": '" + m + "' is not a supported HTTP method (only GET, POST, DELETE are allowed)");
		if (seen.count(m))
			throw ConfigException(ctx + ": duplicate method '" + m + "' in 'methods'");
		seen.insert(m);
	}
}

void ConfigValidator::checkAutoindexVsIndex(const LocationConfig& loc, const std::string& ctx) const
{
	if (loc.autoindex && !loc.index.empty())
		throw ConfigException(ctx + ": 'autoindex on' and 'index' are mutually exclusive -- remove one of them");
}

void ConfigValidator::checkUploadDir(const LocationConfig& loc, const std::string& ctx) const
{
	if (loc.upload_dir.empty())
		return ;

	bool	hasPost = false;

	for (size_t i = 0; i < loc.methods.size(); ++i)
	{
		if (loc.methods[i] == "POST")
		{
			hasPost = true;
			break ;
		}
	}
	if (!hasPost)
		throw ConfigException(ctx + ": 'upload_dir' is set but 'POST' is not in 'methods' -- uploads would always be rejected");
}

void ConfigValidator::checkUploadDirPath(const std::string& path, const std::string& ctx) const
{
	if (path.empty())
		return ;
	if (!startsWith(path, "/"))
		throw ConfigException(ctx + ": 'upload_dir' path '" + path + "' must be an absolute path starting with '/'");
}

void ConfigValidator::checkCgiExtensions(const std::map<std::string, std::string>& cgi, const std::string& ctx) const
{
	std::map<std::string, std::string>::const_iterator	it;

	for (it = cgi.begin(); it != cgi.end(); ++it)
	{
		const std::string&	ext = it->first;
		const std::string&	interp = it->second;

		if (!startsWith(ext, "."))
			throw ConfigException(ctx + ": CGI extension '" + ext + "' must start with '.' (e.g. '.php')");
		if (ext.size() < 2)
			throw ConfigException(ctx + ": CGI extension '" + ext + "' must have at least one character after '.'");
		if (!startsWith(interp, "/"))
			throw ConfigException(ctx + ": CGI interpreter path '" + interp + "' must be an absolute path starting with '/'");
	}
}

Config ConfigValidator::setup(const char* conf)
{
	std::string			source;
	std::ifstream		file(conf);
	std::ostringstream	buf;

	if (!conf)
	{
		std::cerr << "Error: no config file" << std::endl;
	}
	if (!file.is_open())
	{
		std::cerr << "Error: cannot open '" << conf << "'" << std::endl;
	}

	buf << file.rdbuf();
	source = buf.str();

	Config				cfg = {};

	try
	{
		ConfigTokenizer		tokenizer(source);
		std::vector<Token>	tokens = tokenizer.tokenize();

		ConfigParser		parser(tokens);
		cfg = parser.parse();

		ConfigValidator		validator(cfg);
		validator.validate();
	}
	catch(const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
	}
	return (cfg);
}
