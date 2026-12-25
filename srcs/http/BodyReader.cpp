#include "http/BodyReader.hpp"

#include "http/HttpError.hpp"
#include "utils/Text.hpp"

#include <algorithm>

static const std::size_t MAX_LINE_SIZE = 1024;

static bool takeLine(std::string &input, std::string &line)
{
	const std::size_t end = input.find("\r\n");

	if (std::min(end, input.size()) > MAX_LINE_SIZE)
		throw HttpError(400);
	if (end == std::string::npos)
		return false;
	line = input.substr(0, end);
	input.erase(0, end + 2);
	return true;
}

BodyReader::BodyReader() : _state(PLAIN_DATA), _remaining(0), _maxSize(0)
{
}

void BodyReader::expectLength(std::size_t length)
{
	_state = PLAIN_DATA;
	_remaining = length;
}

void BodyReader::expectChunks()
{
	_state = CHUNK_SIZE;
	_remaining = 0;
}

void BodyReader::setMaxSize(std::size_t maxSize)
{
	_maxSize = maxSize;
	if (_remaining > _maxSize)
		throw HttpError(413);
}

bool BodyReader::read(std::string &input, std::string &body)
{
	while (_state != COMPLETE)
		if (!readStep(input, body))
			return false;
	return true;
}

bool BodyReader::readStep(std::string &input, std::string &body)
{
	switch (_state)
	{
		case PLAIN_DATA: return readPlainData(input, body);
		case CHUNK_SIZE: return readChunkSize(input, body);
		case CHUNK_DATA: return readChunkData(input, body);
		case CHUNK_TRAILER: return readTrailer(input);
		case COMPLETE: break;
	}
	return true;
}

void BodyReader::moveData(std::string &input, std::string &body)
{
	const std::size_t count = std::min(input.size(), _remaining);

	body.append(input, 0, count);
	input.erase(0, count);
	_remaining -= count;
}

bool BodyReader::readPlainData(std::string &input, std::string &body)
{
	moveData(input, body);
	if (_remaining > 0)
		return false;
	_state = COMPLETE;
	return true;
}

bool BodyReader::readChunkSize(std::string &input, const std::string &body)
{
	std::string line;

	if (!takeLine(input, line))
		return false;

	const std::string digits = trim(line.substr(0, line.find(';')));

	if (!parseNumber(digits, 16, _remaining))
		throw HttpError(400);
	if (_remaining > _maxSize - body.size())
		throw HttpError(413);
	_state = (_remaining == 0) ? CHUNK_TRAILER : CHUNK_DATA;
	return true;
}

bool BodyReader::readChunkData(std::string &input, std::string &body)
{
	moveData(input, body);
	if (_remaining > 0 || input.size() < 2)
		return false;
	if (!startsWith(input, "\r\n"))
		throw HttpError(400);
	input.erase(0, 2);
	_state = CHUNK_SIZE;
	return true;
}

bool BodyReader::readTrailer(std::string &input)
{
	std::string line;

	if (!takeLine(input, line))
		return false;
	if (line.empty())
		_state = COMPLETE;
	return true;
}
