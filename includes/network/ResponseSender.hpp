#ifndef RESPONSESENDER_HPP
#define RESPONSESENDER_HPP

#include "http/Response.hpp"

#include <cstddef>
#include <string>

class ResponseSender
{
public:
	ResponseSender();
	~ResponseSender();

	void addText(const std::string &text);
	void addResponse(const Response &response, bool keepAlive, bool withBody);

	bool hasPendingData() const;
	std::size_t bufferedBytes() const;
	bool sendSome(int socketFd);

private:
	ResponseSender(const ResponseSender &other);
	ResponseSender &operator=(const ResponseSender &other);

	void openFile(const Response &response);
	void loadFileChunk();
	void closeFile();

	std::string _buffer;
	std::size_t _bytesSent;
	int _fileFd;
	std::size_t _fileRemaining;
};

#endif
