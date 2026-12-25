#ifndef REQUESTPARSER_HPP
#define REQUESTPARSER_HPP

#include "http/BodyReader.hpp"
#include "http/Request.hpp"

#include <cstddef>
#include <string>

class RequestParser
{
public:
	RequestParser();

	void reset();

	bool isHeadComplete() const;
	bool parseHead(std::string &input);
	void applyBodyLimit(std::size_t maxBodySize);
	bool parseBody(std::string &input);

	const Request &request() const;

private:
	void parseRequestLine(const std::string &line);
	void parseTarget();
	void parseHeaderLine(const std::string &line);
	void prepareBody();

	Request _request;
	BodyReader _bodyReader;
	bool _headComplete;
};

#endif
