#include "http/Response.hpp"

#include "http/HttpError.hpp"
#include "http/MimeType.hpp"

#include <sstream>

Response::Response(int responseStatus) : status(responseStatus), fileSize(0)
{
}

void Response::addHeader(const std::string &name, const std::string &value)
{
	headers.push_back(Header(name, value));
}

void Response::setFile(const std::string &path, std::size_t size)
{
	addHeader("Content-Type", mimeType(path));
	filePath = path;
	fileSize = size;
}

bool Response::hasFile() const
{
	return !filePath.empty();
}

bool Response::allowsBody() const
{
	return status != 204 && status != 304;
}

std::string Response::statusLineAndHeaders(bool keepAlive) const
{
	std::ostringstream text;

	text << "HTTP/1.1 " << status << " " << statusText(status) << "\r\n";
	text << "Server: webserv\r\n";
	text << "Date: " << httpDate(std::time(NULL)) << "\r\n";
	text << "Connection: " << (keepAlive ? "keep-alive" : "close") << "\r\n";
	if (allowsBody())
		text << "Content-Length: " << (hasFile() ? fileSize : body.size()) << "\r\n";
	for (std::size_t i = 0; i < headers.size(); ++i)
		text << headers[i].first << ": " << headers[i].second << "\r\n";
	text << "\r\n";
	return text.str();
}

std::string httpDate(std::time_t time)
{
	const std::tm *utc = std::gmtime(&time);
	char buffer[64];

	if (utc == NULL)
		return "Thu, 01 Jan 1970 00:00:00 GMT";
	std::strftime(buffer, sizeof(buffer), "%a, %d %b %Y %H:%M:%S GMT", utc);
	return buffer;
}
