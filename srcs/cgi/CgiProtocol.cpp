#include "cgi/CgiProtocol.hpp"

#include "http/HttpError.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <cctype>
#include <map>

static const int NO_STATUS = 0;

static std::string variableName(const std::string &headerName)
{
	std::string name = "HTTP_";

	for (std::size_t i = 0; i < headerName.size(); ++i)
	{
		const unsigned char letter = static_cast<unsigned char>(headerName[i]);

		name += (letter == '-') ? '_' : static_cast<char>(std::toupper(letter));
	}
	return name;
}

static void addHeaderVariables(const Request &request, std::vector<std::string> &variables)
{
	std::map<std::string, std::string>::const_iterator header;

	for (header = request.headers.begin(); header != request.headers.end(); ++header)
		if (header->first != "proxy")
			variables.push_back(variableName(header->first) + "=" + header->second);
}

std::vector<std::string> buildCgiEnvironment(const Request &request, const std::string &scriptPath,
	const std::string &clientAddress, int serverPort)
{
	const std::string host = request.header("host");
	const std::string port = toString(static_cast<unsigned long>(serverPort));
	std::vector<std::string> variables;

	variables.push_back("GATEWAY_INTERFACE=CGI/1.1");
	variables.push_back("SERVER_SOFTWARE=webserv");
	variables.push_back("SERVER_PROTOCOL=" + request.version);
	variables.push_back("SERVER_NAME=" + host.substr(0, host.rfind(':')));
	variables.push_back("SERVER_PORT=" + port);
	variables.push_back("REMOTE_ADDR=" + clientAddress);
	variables.push_back("REQUEST_METHOD=" + request.method);
	variables.push_back("REQUEST_URI=" + request.target);
	variables.push_back("QUERY_STRING=" + request.query);
	variables.push_back("SCRIPT_NAME=" + request.path);
	variables.push_back("SCRIPT_FILENAME=" + fileNameOf(scriptPath));
	variables.push_back("PATH_INFO=");
	variables.push_back("CONTENT_TYPE=" + request.header("content-type"));
	variables.push_back("CONTENT_LENGTH=" + toString(request.body.size()));
	variables.push_back("REDIRECT_STATUS=200");
	variables.push_back("PATH=/usr/local/bin:/usr/bin:/bin");
	addHeaderVariables(request, variables);
	return variables;
}

static int parseStatus(const std::string &value)
{
	unsigned long status = 0;

	if (!parseNumber(value.substr(0, value.find(' ')), 10, status) || status < 200 || status > 599)
		throw HttpError(502);
	return static_cast<int>(status);
}

static bool isServerHeader(const std::string &lowerCaseName)
{
	return lowerCaseName == "connection" || lowerCaseName == "transfer-encoding" ||
		lowerCaseName == "date" || lowerCaseName == "server";
}

static void readHeaderLine(const std::string &line, Response &response, std::size_t &bodySize)
{
	const std::size_t colon = line.find(':');

	if (colon == std::string::npos || colon == 0 || hasControlCharacter(line))
		throw HttpError(502);

	const std::string name = line.substr(0, colon);
	const std::string lowerCaseName = toLower(name);
	const std::string value = trim(line.substr(colon + 1));

	if (isServerHeader(lowerCaseName))
		return;
	if (lowerCaseName == "status")
		response.status = parseStatus(value);
	else if (lowerCaseName == "content-length")
	{
		if (!parseNumber(value, 10, bodySize))
			throw HttpError(502);
	}
	else
		response.addHeader(name, value);
	if (lowerCaseName == "location" && response.status == NO_STATUS)
		response.status = 302;
}

Response parseCgiOutput(const std::string &output)
{
	Response response(NO_STATUS);
	std::size_t bodySize = std::string::npos;
	std::size_t lineStart = 0;
	std::string line;

	do
	{
		const std::size_t lineEnd = output.find('\n', lineStart);

		if (lineEnd == std::string::npos)
			throw HttpError(502);
		line = trim(output.substr(lineStart, lineEnd - lineStart));
		if (!line.empty())
			readHeaderLine(line, response, bodySize);
		lineStart = lineEnd + 1;
	} while (!line.empty());
	if (response.status == NO_STATUS)
		response.status = 200;
	if (response.allowsBody())
		response.body = output.substr(lineStart, bodySize);
	return response;
}
