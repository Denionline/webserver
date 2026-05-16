#include "HttpHandler.hpp"

HttpHandler::HttpHandler()
{
}

HttpHandler::~HttpHandler()
{
}

const LocationConfig* HttpHandler::_matchLocation(const HttpRequest& req, const Config& cfg, const ServerConfig& server) const
{
	const LocationConfig* best = NULL;
	size_t bestLen = 0;

	for (size_t i = 0; i < cfg.servers.size(); ++i)
	{
		const ServerConfig& candidate = cfg.servers[i];

		if (candidate.host != server.host || candidate.port != server.port)
			continue;

		for (size_t j = 0; j < candidate.locations.size(); ++j)
		{
			const LocationConfig& loc = candidate.locations[j];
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
		std::ifstream ifs(it->second.c_str(), std::ios::binary);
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

void HttpHandler::_buildGetResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const
{
	std::string rel = req.getUri().substr(loc.path.size());

	if (rel.empty() || rel[0] != '/')
		rel = "/" + rel;

	std::string fspath = loc.root + rel;

	if (fspath.size() > 1 && fspath[fspath.size() - 1] == '/')
		fspath.erase(fspath.size() - 1);

	struct stat st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		res.setStatus(404, "Not Found");
		res.setBody("<html><body><h1>404 Not Found</h1></body></html>\n", getMime(fspath));
		return;
	}

	if (S_ISREG(st.st_mode))
	{
		std::ifstream ifs(fspath.c_str(), std::ios::binary);
		if (!ifs.is_open())
		{
			res.setStatus(403, "Forbidden");
			res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", getMime(fspath));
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
		if (!loc.index.empty())
		{
			std::string idx = fspath + "/" + loc.index;
			std::ifstream ifs(idx.c_str(), std::ios::binary);

			if (ifs.is_open())
			{
				std::ostringstream contents;
				contents << ifs.rdbuf();

				res.setStatus(200, "OK");
				res.setBody(contents.str(), getMime(idx));
				return;
			}
		}
		res.setStatus(403, "Forbidden");
		res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", "text/html");

		if (loc.autoindex)
		{
			DIR* dir = opendir(fspath.c_str());
			if (!dir)
			{
				res.setStatus(403, "Forbidden");
				res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", getMime(fspath));
				return;
			}

			std::ostringstream html;
			html << "<html><head><title>Index of " << req.getUri()
				 << "</title></head><body>\n<h1>Index of " << req.getUri()
				 << "</h1><hr><pre>\n";

			struct dirent* entry;
			while ((entry = readdir(dir)) != NULL)
			{
				std::string name = entry->d_name;
				html << "<a href=\"" << req.getUri();
				if (req.getUri()[req.getUri().size() - 1] != '/')
					html << "/";
				html << name << "\">" << name << "</a>\n";
			}
			closedir(dir);

			html << "</pre><hr></body></html>\n";
			res.setStatus(200, "OK");
			res.setBody(html.str(), getMime(fspath));
			return;
		}
		res.setStatus(403, "Forbidden");
		res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", getMime(fspath));
		return;
	}
	res.setStatus(404, "Not Found");
	res.setBody("<html><body><h1>404 Not Found</h1></body></html>\n", getMime(fspath));
}

void HttpHandler::_buildPostResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const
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

		std::string dest = loc.upload_dir + "/" + filename;
		std::ofstream ofs(dest.c_str(), std::ios::binary);

		if (!ofs.is_open())
		{
			res.setStatus(500, "Internal Server Error");
			res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
			return;
		}

		ofs.write(req.getBody().c_str(), static_cast<std::streamsize>(req.getBody().size()));
		if (!ofs)
		{
			res.setStatus(500, "Internal Server Error");
			res.setBody("<html><body><h1>500 Internal Server Error</h1></body></html>\n", "text/html");
			return;
		}

		res.setStatus(201, "Created");
		res.setBody("File uploaded: " + filename + "\n", "text/plain");
		return;
	}

	res.setStatus(204, "No Content");
	res.setBody("", "text/plain");
}

void HttpHandler::_buildDeleteResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const
{
	std::string rel = req.getUri().substr(loc.path.size());

	if (rel.empty() || rel[0] != '/')
		rel = "/" + rel;

	std::string fspath = loc.root + rel;
	struct stat st;

	if (stat(fspath.c_str(), &st) != 0)
	{
		res.setStatus(404, "Not Found");
		res.setBody("<html><body><h1>404 Not Found</h1></body></html>\n", "text/html");
		return;
	}

	if (!S_ISREG(st.st_mode))
	{
		res.setStatus(403, "Forbidden");
		res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", "text/html");
		return;
	}

	if (std::remove(fspath.c_str()) != 0)
	{
		res.setStatus(403, "Forbidden");
		res.setBody("<html><body><h1>403 Forbidden</h1></body></html>\n", "text/html");
		return;
	}

	res.setStatus(200, "OK");
	res.setBody("File deleted.\n", "text/plain");
}

HttpResponse HttpHandler::handleRequest(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer)
{
	HttpResponse res;

	const ServerConfig&	server = _selectServer(req, cfg, defaultServer);

	if (server.client_max_body_size > 0 && req.getBody().size() > server.client_max_body_size)
	{
		_buildErrorResponse(res, server, 413, "Content Too Large");
		return (res);
}

	const LocationConfig* loc = _matchLocation(req, cfg, server);

	if (!loc)
	{
		_buildErrorResponse(res, server, 404, "Not Found");
		return res;
	}

	if (!loc->redirect.empty())
	{
		std::map<int, std::string>::const_iterator it = loc->redirect.begin();
		res.setStatus(it->first, "Moved");
		res.setHeader("Location", it->second);
		res.setBody("", "text/plain");
		return res;
	}

	bool methodOk = false;
	for (size_t i = 0; i < loc->methods.size(); ++i)
	{
		if (loc->methods[i] == req.getMethod())
		{
			methodOk = true;
			break;
		}
	}

	if (!methodOk)
	{
		_buildErrorResponse(res, server, 405, "Method Not Allowed");
		res.setHeader("Allow", "GET, POST, DELETE");
		return res;
	}

	if (req.getMethod() == "GET")
		_buildGetResponse(res, req, *loc);
	else if (req.getMethod() == "POST")
		_buildPostResponse(res, req, *loc);
	else if (req.getMethod() == "DELETE")
		_buildDeleteResponse(res, req, *loc);
	else
		_buildErrorResponse(res, server, 501, "Not Implemented");

	return res;
}

std::string HttpHandler::getMime(const std::string& path) {
		const struct { const char* ext; const char* mime; } mime_table[] = {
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
	for (int i = 0; mime_table[i].ext != NULL; i++) {
		if (ext == mime_table[i].ext) {
			return (mime_table[i].mime);
		}
	}

	return ("application/octet-stream");
}