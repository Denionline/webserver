#pragma once

#include "HttpResponse.hpp"
#include "HttpRequest.hpp"
#include "Config.hpp"
#include "CgiHandler.hpp"

#include <string>
#include <algorithm>
#include <sys/stat.h>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cstddef>
#include <cstdio>
#include <cerrno>
#include <fcntl.h>

class HttpHandler {
	private:
		const LocationConfig*	_matchLocation(const HttpRequest& req, const ServerConfig& server) const;
		const ServerConfig&		_selectServer(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer) const;
		void					_buildErrorResponse(HttpResponse& res, const ServerConfig& server, int code, const std::string& reason) const;
		void					_buildGetResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const;
		void					_buildPostResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const;
		void					_buildDeleteResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server) const;
		std::string				_buildFsPath(const std::string& root, const std::string& locationPath, const std::string& requestUri) const;
		std::string				_buildAutoindex(const std::string& fspath, const std::string& uri) const;
		std::string				_normalisePath(const std::string& path) const;
		void					_executeCgi(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc, const ServerConfig& server, const std::string& fspath, const std::string& interpreter) const;

	public:
		HttpHandler();
		~HttpHandler();

		HttpResponse			handleRequest(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer);
		static std::string		getMime(const std::string& path);
};