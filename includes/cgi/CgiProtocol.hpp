#ifndef CGIPROTOCOL_HPP
#define CGIPROTOCOL_HPP

#include "http/Request.hpp"
#include "http/Response.hpp"

#include <string>
#include <vector>

std::vector<std::string> buildCgiEnvironment(const Request &request, const std::string &scriptPath,
	const std::string &clientAddress, int serverPort);

Response parseCgiOutput(const std::string &output);

#endif
