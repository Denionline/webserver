#include "HttpHandler.hpp"

static bool entryLess(const std::string& a, const std::string& b)
{
	return (a < b);
}

static bool isCgiRequest(const LocationConfig& loc, const std::string& fspath)
{
	if (fspath.empty())
		return (false);
	if (CgiHandler::findInterpreter(loc, fspath).empty())
		return (false);
	return (true);
}

HttpHandler::HttpHandler()
{
}

HttpHandler::~HttpHandler()
{
}

const LocationConfig* HttpHandler::_matchLocation(const HttpRequest& req, const ServerConfig& server) const
{
	const LocationConfig* best = NULL;
	size_t bestLen = 0;

	for (size_t j = 0; j < server.locations.size(); ++j)
	{
		const LocationConfig& loc = server.locations[j];
		const std::string& path = loc.path;

		if (req.getUri().compare(0, path.size(), path) != 0)
			continue;

		size_t after = path.size();
		if (after < req.getUri().size() && req.getUri()[after] != '/' && path != "/")
			continue;

		if (path.size() > bestLen)
		{
			best = &loc;
			bestLen = path.size();
		}
	}
	return best;
}

const ServerConfig &HttpHandler::_selectServer(const HttpRequest &req, const Config &cfg, const ServerConfig &defaultServer) const
{
	std::string hostHeader = req.getHeader("Host");

	size_t	colon = hostHeader.find(':');
	if (colon != std::string::npos)
		hostHeader = hostHeader.substr(0, colon);

	if (hostHeader.empty())
		return (defaultServer);
	for (size_t i = 0; i < cfg.servers.size(); ++i)
	{
		const ServerConfig&	canditate = cfg.servers[i];
		if (canditate.host == defaultServer.host && canditate.port == defaultServer.port)
		{
			if (canditate.server_name == hostHeader)
				return (canditate);
		}
	}
	return defaultServer;
}

void HttpHandler::_buildErrorResponse(HttpResponse& res, const ServerConfig& server, int code, const std::string& reason) const
{
	std::map<int, std::string>::const_iterator it = server.error_pages.find(code);

	if (it != server.error_pages.end())
	{
		std::ifstream ifs((server.root + it->second).c_str());
		if (ifs.is_open())
		{
			std::ostringstream contents;
			contents << ifs.rdbuf();
			res.setStatus(code, reason);
			res.setBody(contents.str(), "text/html");
			return;
		}
	}

	std::ostringstream body;
	body << "<html><head><title>" << code << " " << reason
		 << "</title></head><body><h1>" << code << " " << reason
		 << "</h1></body></html>\n";

	res.setStatus(code, reason);
	res.setBody(body.str(), "text/html");
}

void HttpHandler::_buildGetResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const
{
	std::string fspath = _buildFsPath(loc.root, loc.path, req.getUri());

	if (fspath.empty())
	{
		_buildErrorResponse(res, server, 403, "Forbidden");
		return ;
	}

	struct stat st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		// Try upload_dir fallback if configured: some uploads are saved
		// to loc.root + loc.upload_dir while the GET resolves root + rel URI.
		if (!loc.upload_dir.empty())
		{
			std::string rel = req.getUri().substr(loc.path.size());
			if (rel.empty() || rel[0] != '/')
				rel = "/" + rel;
			rel = _normalisePath(rel);
			std::string filename = rel;
			size_t slash = filename.rfind('/');
			if (slash != std::string::npos)
				filename = filename.substr(slash + 1);

			if (!filename.empty())
			{
				std::string alt = loc.root + loc.upload_dir + "/" + filename;
				if (stat(alt.c_str(), &st) == 0 && S_ISREG(st.st_mode))
				{
					std::ifstream ifs(alt.c_str(), std::ios::binary);
					if (!ifs.is_open())
					{
						_buildErrorResponse(res, server, 403, "Forbidden");
						return;
					}

					std::ostringstream contents;
					contents << ifs.rdbuf();

					res.setStatus(200, "OK");
					res.setBody(contents.str(), getMime(alt));
					return;
				}
			}
		}

		_buildErrorResponse(res, server, 404, "Not Found");
		return;
	}

	if (S_ISREG(st.st_mode))
	{
		std::ifstream ifs(fspath.c_str(), std::ios::binary);
		if (!ifs.is_open())
		{
			_buildErrorResponse(res, server, 403, "Forbidden");
			return;
		}

		std::ostringstream contents;
		contents << ifs.rdbuf();

		res.setStatus(200, "OK");
		res.setBody(contents.str(), getMime(fspath));
		return;
	}

	if (S_ISDIR(st.st_mode))
	{
		if (!loc.upload_dir.empty())
		{
			std::string uri = req.getUri();
			std::string locPath = loc.path;
			if (locPath.size() > 1 && locPath[locPath.size() - 1] == '/')
				locPath.erase(locPath.size() - 1);

			if (uri == loc.path || uri == locPath || uri == loc.path + "/")
			{
				std::string listDir = loc.root + loc.upload_dir;

				DIR* dir = opendir(listDir.c_str());
				if (!dir)
				{
					_buildErrorResponse(res, server, 403, "Forbidden");
					return;
				}

				std::vector<std::string> entries;
				struct dirent* entry;
				while ((entry = readdir(dir)) != NULL)
				{
					std::string name(entry->d_name);
					if (name == "." || name == "..")
						continue;
					entries.push_back(name);
				}
				closedir(dir);

				std::ostringstream json;
				json << "[";
				for (size_t i = 0; i < entries.size(); ++i)
				{
					std::string	name = entries[i];
					std::string	full = listDir + "/" + name;
					struct stat	fst;
					size_t		size = 0;

					if (stat(full.c_str(), &fst) == 0 && S_ISREG(fst.st_mode))
						size = static_cast<size_t>(fst.st_size);

					std::string type = getMime(name);

					std::string esc;
					for (size_t j = 0; j < name.size(); ++j)
					{
						char c = name[j];
						if (c == '"' || c == '\\') esc += '\\';
						esc += c;
					}

					if (i > 0) json << ",";
					json << "{\"name\":\"" << esc << "\",\"size\":" << size << ",\"type\":\"" << type << "\"}";
				}
				json << "]";

				res.setStatus(200, "OK");
				res.setBody(json.str(), "application/json");
				return;
			}
		}

		if (!loc.index.empty())
		{
			std::string indexName = loc.index;
			if (!indexName.empty() && indexName[0] == '/')
				indexName = indexName.substr(1);
			std::string indexPath = fspath + "/" + indexName;
			std::ifstream ifs(indexPath.c_str(), std::ios::binary);

			if (ifs.is_open())
			{
				std::ostringstream contents;
				contents << ifs.rdbuf();

				res.setStatus(200, "OK");
				res.setBody(contents.str(), getMime(indexPath));
				return;
			}
			struct stat idxSt;
			if (stat(indexPath.c_str(), &idxSt) != 0)
			{
				_buildErrorResponse(res, server, 404, "Not Found");
				return;
			}
			_buildErrorResponse(res, server, 403, "Forbidden");
			return;
		}

		if (loc.autoindex)
		{
			std::string listing = _buildAutoindex(fspath, req.getUri());
			if (listing.empty())
			{
				_buildErrorResponse(res, server, 403, "Forbidden");
				return;
			}
			res.setStatus(200, "OK");
			res.setBody(listing, "text/html");
			return;
		}
		_buildErrorResponse(res, server, 403, "Forbidden");
		return;
	}
	_buildErrorResponse(res, server, 404, "Not Found");
}

void HttpHandler::_buildPostResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const
{
	if (!loc.upload_dir.empty())
	{
		std::string filename = req.getUri();
		size_t slash = filename.rfind('/');

		if (slash != std::string::npos)
			filename = filename.substr(slash + 1);

		if (filename.empty())
		{
			std::ostringstream ts;
			ts << std::time(NULL);
			filename = "upload_" + ts.str();
		}

		std::string dest = loc.root + loc.upload_dir + "/" + filename;
		std::ofstream ofs(dest.c_str(), std::ios::binary);

		if (!ofs.is_open())
		{
			_buildErrorResponse(res, server, 500, "Internal Server Error");
			return;
		}

		ofs.write(req.getBody().c_str(), static_cast<std::streamsize>(req.getBody().size()));
		if (!ofs)
		{
			_buildErrorResponse(res, server, 500, "Internal Server Error");
			return;
		}

		res.setStatus(201, "Created");
		res.setBody("File uploaded: " + filename + "\n", "text/plain");
		return;
	}
	std::string fspath = _buildFsPath(loc.root, loc.path, req.getUri());
	struct stat st;
	if (fspath.empty() || stat(fspath.c_str(), &st) != 0)
	{
		_buildErrorResponse(res, server, 404, "Not Found");
		return;
	}
	_buildErrorResponse(res, server, 500, "Internal Server Error");
}

void HttpHandler::_buildDeleteResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const
{
	std::string fspath = _buildFsPath(loc.root + loc.upload_dir, loc.path, req.getUri());

	if (fspath.empty())
	{
		_buildErrorResponse(res, server, 403, "Forbidden");
		return ;
	}

	struct stat st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		_buildErrorResponse(res, server, 404, "Not Found");
		return;
	}

	if (!S_ISREG(st.st_mode))
	{
		_buildErrorResponse(res, server, 403, "Forbidden");
		return;
	}

	errno = 0;
	if (std::remove(fspath.c_str()) != 0)
	{
		if (errno == EACCES || errno == EPERM) {
			_buildErrorResponse(res, server, 403, "Forbidden");
		}
		else {
			_buildErrorResponse(res, server, 500, "Internal Server Error");
		}
		return;
	}

	res.setStatus(204, "No Content");
	res.setBody("", "text/plain");
}

HttpResponse HttpHandler::handleRequest(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer, CgiStartResult* cgiOut)
{
	HttpResponse res;

	const ServerConfig&	server = _selectServer(req, cfg, defaultServer);

	if (server.client_max_body_size > 0 && req.getBody().size() > server.client_max_body_size)
	{
		_buildErrorResponse(res, server, 413, "Content Too Large");
		return (res);
	}

	const LocationConfig* loc = _matchLocation(req, server);

	if (!loc)
	{
		_buildErrorResponse(res, server, 404, "Not Found");
		return res;
	}

	size_t maxBody = (loc->client_max_body_size > 0) ? loc->client_max_body_size : server.client_max_body_size;
	if (maxBody > 0 && req.getBody().size() > maxBody)
	{
		_buildErrorResponse(res, server, 413, "Content Too Large");
		return (res);
	}

	if (!loc->redirect.empty())
	{
		std::map<int, std::string>::const_iterator it = loc->redirect.begin();
		std::string reason;
		switch (it->first)
		{
			case 301:
			{
				reason = "Moved Permanently";
				break ;
			}
			case 302:
			{
				reason = "Found";
				break ;
			}
			case 303:
			{
				reason = "See Other";
				break ;
			}
			case 307:
			{
				reason = "Temporary Redirect";
				break ;
			}
			case 308:
			{
				reason = "Permanent Redirect";
				break ;
			}
			default:
			{
				reason = "Redirect";
				break ;
			}
		}
		res.setStatus(it->first, reason);
		res.setHeader("Location", it->second);
		res.setBody("", "text/plain");
		return res;
	}

	bool methodOk = false;
	for (size_t i = 0; i < loc->methods.size(); ++i)
	{
		// Allow HEAD when GET is permitted by configuration
		if (loc->methods[i] == req.getMethod() || (req.getMethod() == "HEAD" && loc->methods[i] == "GET"))
		{
			methodOk = true;
			break;
		}
	}

	if (!methodOk)
	{
		_buildErrorResponse(res, server, 405, "Method Not Allowed");
		std::string allow;
		for (size_t i = 0; i < loc->methods.size(); ++i)
		{
			if (i > 0)
				allow += ", ";
			allow += loc->methods[i];
		}
		res.setHeader("Allow", allow);
		return res;
	}

	if (req.getMethod() == "GET" || req.getMethod() == "HEAD" || req.getMethod() == "POST")
	{
		std::string fspath = _buildFsPath(loc->root, loc->path, req.getPath());
		if (isCgiRequest(*loc, fspath))
		{
			std::string interpreter = CgiHandler::findInterpreter(*loc, fspath);
			if (cgiOut != NULL)
			{
				CgiHandler cgi(req, server, *loc, fspath, interpreter);

				*cgiOut = cgi.start();
				return (res);
			}
			CgiHandler cgi(req, server, *loc, fspath, interpreter);
			cgi.execute(res);
			return (res);
		}
	}
	if (req.getMethod() == "GET" || req.getMethod() == "HEAD")
		_buildGetResponse(res, req, *loc, server);
	else if (req.getMethod() == "POST")
		_buildPostResponse(res, req, *loc, server);
	else if (req.getMethod() == "DELETE")
		_buildDeleteResponse(res, req, *loc, server);
	else
		_buildErrorResponse(res, server, 501, "Not Implemented");

	// For HEAD requests, return the same headers as GET but no body.
	if (req.getMethod() == "HEAD")
	{
		std::string cl = res.getHeader("Content-Length");
		std::string ct = res.getHeader("Content-Type");
		res.setBody("");
		if (!cl.empty())
			res.setHeader("Content-Length", cl);
		if (!ct.empty())
			res.setHeader("Content-Type", ct);
	}

	return res;
}

std::string HttpHandler::getMime(const std::string& path)
{
	struct MimeEntry { const char* ext; const char* mime; };
	static const MimeEntry table[] = {
		{ ".html", "text/html" },
		{ ".css", "text/css" },
		{ ".js",  "application/javascript" },
		{ ".json", "application/json" },
		{ ".png", "image/png" },
		{ ".jpg", "image/jpeg" },
		{ ".jpeg", "image/jpeg" },
		{ ".gif", "image/gif" },
		{ ".svg", "image/svg+xml" },
		{ ".ico", "image/x-icon" },
		{ ".txt", "text/plain" },
		{ ".pdf", "application/pdf" },
		{ NULL , NULL}
	};

	size_t	dot = path.rfind('.');
	if (dot == std::string::npos) {
		return "application/octet-stream";
	}

	std::string	ext = path.substr(dot);
	for (int i = 0; table[i].ext != NULL; ++i)
	{
		if (ext == table[i].ext)
			return (table[i].mime);
	}

	return ("application/octet-stream");
}

std::string HttpHandler::_buildFsPath(const std::string& root, const std::string& locationPath, const std::string& requestUri) const
{
	std::string		rel = requestUri.substr(locationPath.size());

	if (rel.empty() || rel[0] != '/')
		rel = "/" + rel;
	rel = _normalisePath(rel);

	std::string		path = root + rel;

	if (path.size() > 1 && path[path.size() - 1] == '/')
		path.erase(path.size() - 1);
	if (path != root)
	{
		std::string		expectedPrefix = root + "/";

		if (path.compare(0, expectedPrefix.size(), expectedPrefix) != 0)
			return ("");
	}
	return (path);
}

std::string HttpHandler::_buildAutoindex(const std::string& fspath, const std::string& uri) const
{
	DIR*						dir = opendir(fspath.c_str());

	if (!dir)
		return ("");

	std::vector<std::string>	entries;
	struct dirent*				entry;

	while ((entry = readdir(dir)) != NULL)
	{
		std::string		name(entry->d_name);

		if (name == ".")
			continue ;
		entries.push_back(name);
	}
	closedir(dir);
	std::sort(entries.begin(), entries.end(), entryLess);

	std::string					base = uri;

	if (base.empty() || base[base.size() - 1] != '/')
		base += '/';

	std::ostringstream			html;

	html	<< "<!DOCTYPE html>\n"
			<< "<html>\n"
			<< "<head><meta charset=\"utf-8\">"
			<< "<title>Index of " << uri << "</title></head>\n"
			<< "<body>\n"
			<< "<h1>Index of " << uri << "</h1>\n"
			<< "<hr>\n"
			<< "<pre>\n";
	for (size_t i = 0; i < entries.size(); ++i)
	{
		const std::string&	name = entries[i];
		struct stat			st;
		std::string			fullPath = fspath + "/" + name;
		bool				isDir = (stat(fullPath.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
		std::string			display;
		std::string			href;

		if (isDir)
		{
			display = name + "/";
			href = base + name + "/";
		}
		else
		{
			display = name;
			href = base + name;
		}
		html << "<a href=\"" << href << "\">" << display << "</a>\n";
	}
	html	<< "</pre>\n"
			<< "<hr>\n"
			<< "</body>\n"
			<< "</html>\n";
	return (html.str());
}

std::string HttpHandler::_normalisePath(const std::string& path) const
{
	std::vector<std::string>	stack;
	size_t						i = 0;

	while (i < path.size())
	{
		if (path[i] == '/')
		{
			++i;
			continue ;
		}

		size_t			start = i;

		while (i < path.size() && path[i] != '/')
			++i;

		std::string		seg = path.substr(start, i - start);

		if (seg == ".")
			continue ;
		else if (seg == "..")
		{
			if (!stack.empty())
				stack.pop_back();
		}
		else
			stack.push_back(seg);
	}
	if (stack.empty())
		return ("/");

	std::string					result;

	for (size_t j = 0; j < stack.size(); ++j)
		result += "/" + stack[j];
	return (result);
}