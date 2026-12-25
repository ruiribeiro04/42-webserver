#ifndef RESPONSE_HPP
#define RESPONSE_HPP

#include <cstddef>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

struct Response
{
	typedef std::pair<std::string, std::string> Header;

	int status;
	std::vector<Header> headers;
	std::string body;
	std::string filePath;
	std::size_t fileSize;

	explicit Response(int responseStatus);

	void addHeader(const std::string &name, const std::string &value);
	void setFile(const std::string &path, std::size_t size);
	bool hasFile() const;
	bool allowsBody() const;
	std::string statusLineAndHeaders(bool keepAlive) const;
};

std::string httpDate(std::time_t time);

#endif
