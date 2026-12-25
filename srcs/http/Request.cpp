#include "http/Request.hpp"

#include "utils/Text.hpp"

bool Request::hasHeader(const std::string &lowerCaseName) const
{
	return headers.count(lowerCaseName) == 1;
}

std::string Request::header(const std::string &lowerCaseName) const
{
	const std::map<std::string, std::string>::const_iterator found = headers.find(lowerCaseName);

	if (found == headers.end())
		return "";
	return found->second;
}

bool Request::wantsKeepAlive() const
{
	const std::string connection = toLower(header("connection"));

	if (version == "HTTP/1.1")
		return connection.find("close") == std::string::npos;
	return connection.find("keep-alive") != std::string::npos;
}

bool Request::waitsForContinue() const
{
	return version == "HTTP/1.1" && toLower(header("expect")) == "100-continue";
}

bool isImplementedMethod(const std::string &method)
{
	return method == "GET" || method == "HEAD" || method == "POST" || method == "DELETE";
}
