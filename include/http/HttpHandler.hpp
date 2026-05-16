#pragma once

#include "HttpResponse.hpp"
#include "HttpRequest.hpp"
#include "Config.hpp"

#include <string>
#include <sys/stat.h>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cstdio>

class HttpHandler {
	private:
		const LocationConfig*	_matchLocation(const HttpRequest& req, const Config& cfg, const ServerConfig& server) const;
		const ServerConfig&		_selectServer(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer) const;
		void					_buildErrorResponse(HttpResponse& res, const ServerConfig& server, int code, const std::string& reason) const;
		void					_buildGetResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const;
		void					_buildPostResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const;
		void					_buildDeleteResponse(HttpResponse& res, const HttpRequest& req, const LocationConfig& loc) const;

	public:
		HttpHandler();
		~HttpHandler();

		HttpResponse			handleRequest(const HttpRequest& req, const Config& cfg, const ServerConfig& defaultServer);
		static std::string		getMime(const std::string& path);
};