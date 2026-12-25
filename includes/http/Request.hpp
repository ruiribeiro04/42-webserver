#ifndef REQUEST_HPP
#define REQUEST_HPP

#include <map>
#include <string>

struct Request
{
	std::string method;
	std::string target;
	std::string path;
	std::string query;
	std::string version;
	std::map<std::string, std::string> headers;
	std::string body;

	bool hasHeader(const std::string &lowerCaseName) const;

	std::string header(const std::string &lowerCaseName) const;

	bool wantsKeepAlive() const;
	bool waitsForContinue() const;
};

bool isImplementedMethod(const std::string &method);

#endif
