#ifndef REQUESTHANDLER_HPP
#define REQUESTHANDLER_HPP

#include "config/ServerConfig.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"

#include <string>

class RequestHandler
{
public:
	RequestHandler(const Request &request, const ServerConfig &server, const Location &location);

	bool isCgi() const;
	const std::string &interpreter() const;
	const std::string &filePath() const;

	Response handle() const;

private:
	std::string findFile() const;
	std::string findInterpreter() const;

	Response refuseMethod() const;
	Response serveDirectory() const;
	Response redirectToDirectory() const;
	Response serveFile() const;
	Response deleteFile() const;

	const Request &_request;
	const ServerConfig &_server;
	const Location &_location;
	const std::string _filePath;
	const std::string _interpreter;
};

#endif
