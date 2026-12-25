#include "network/ResponseSender.hpp"

#include "http/HttpError.hpp"
#include "network/Socket.hpp"

#include <algorithm>
#include <stdexcept>

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

static const std::size_t FILE_CHUNK_SIZE = 64 * 1024;

ResponseSender::ResponseSender() : _bytesSent(0), _fileFd(-1), _fileRemaining(0)
{
}

ResponseSender::~ResponseSender()
{
	closeFile();
}

void ResponseSender::addText(const std::string &text)
{
	_buffer += text;
}

void ResponseSender::addResponse(const Response &response, bool keepAlive, bool withBody)
{
	if (withBody && response.fileSize > 0)
		openFile(response);
	_buffer += response.statusLineAndHeaders(keepAlive);
	if (withBody)
		_buffer += response.body;
	if (_fileRemaining > 0)
		loadFileChunk();
}

void ResponseSender::openFile(const Response &response)
{
	closeFile();
	_fileFd = open(response.filePath.c_str(), O_RDONLY);
	if (_fileFd == -1 || !setCloseOnExec(_fileFd))
		throw HttpError(500);
	_fileRemaining = response.fileSize;
}

void ResponseSender::closeFile()
{
	if (_fileFd != -1)
		close(_fileFd);
	_fileFd = -1;
	_fileRemaining = 0;
}

bool ResponseSender::hasPendingData() const
{
	return !_buffer.empty();
}

std::size_t ResponseSender::bufferedBytes() const
{
	return _buffer.size();
}

bool ResponseSender::sendSome(int socketFd)
{
	const char *start = _buffer.data() + _bytesSent;
	const ssize_t count = send(socketFd, start, _buffer.size() - _bytesSent, 0);

	if (count <= 0)
		return false;
	_bytesSent += static_cast<std::size_t>(count);
	if (_bytesSent == _buffer.size())
	{
		std::string().swap(_buffer);
		_bytesSent = 0;
		if (_fileRemaining > 0)
			loadFileChunk();
	}
	return true;
}

void ResponseSender::loadFileChunk()
{
	char chunk[FILE_CHUNK_SIZE];
	const std::size_t wanted = std::min(_fileRemaining, sizeof(chunk));
	const ssize_t count = read(_fileFd, chunk, wanted);

	if (count <= 0)
		throw std::runtime_error("a file became shorter while being sent");
	_buffer.append(chunk, static_cast<std::size_t>(count));
	_fileRemaining -= static_cast<std::size_t>(count);
	if (_fileRemaining == 0)
		closeFile();
}
