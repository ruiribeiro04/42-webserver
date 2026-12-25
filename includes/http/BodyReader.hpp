#ifndef BODYREADER_HPP
#define BODYREADER_HPP

#include <cstddef>
#include <string>

class BodyReader
{
public:
	BodyReader();

	void expectLength(std::size_t length);
	void expectChunks();
	void setMaxSize(std::size_t maxSize);

	bool read(std::string &input, std::string &body);

private:
	enum State
	{
		PLAIN_DATA,
		CHUNK_SIZE,
		CHUNK_DATA,
		CHUNK_TRAILER,
		COMPLETE
	};

	bool readStep(std::string &input, std::string &body);
	bool readPlainData(std::string &input, std::string &body);
	bool readChunkSize(std::string &input, const std::string &body);
	bool readChunkData(std::string &input, std::string &body);
	bool readTrailer(std::string &input);
	void moveData(std::string &input, std::string &body);

	State _state;
	std::size_t _remaining;
	std::size_t _maxSize;
};

#endif
