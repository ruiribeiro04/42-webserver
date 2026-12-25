#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "cgi/CgiProcess.hpp"
#include "config/ServerConfig.hpp"
#include "http/RequestHandler.hpp"
#include "http/RequestParser.hpp"
#include "http/Response.hpp"
#include "network/ResponseSender.hpp"

#include <cstddef>
#include <ctime>
#include <string>

class Client
{
public:
	Client(int socketFd, const ServerConfig &server, const std::string &address, int serverPort);
	~Client();

	int socketFd() const;
	int cgiInputFd() const;
	int cgiOutputFd() const;
	int wantedEvents() const;
	std::size_t bufferedBytes() const;

	void handleEvents(int fd, int events);
	void checkTimeout(std::time_t now);

	void markClosed();
	bool isClosed() const;

private:
	enum State
	{
		READING_REQUEST,
		RUNNING_CGI,
		SENDING_RESPONSE,
		WAITING_FOR_HANGUP,
		CLOSED
	};

	Client(const Client &other);
	Client &operator=(const Client &other);

	void enterState(State state, int timeoutInSeconds);
	void restartTimer(int timeoutInSeconds);
	const Location &location() const;

	void handleSocket(int events);
	void receiveBytes();
	void parseInput();
	void acceptHead();
	void handleRequest();

	void startCgi(const RequestHandler &handler);
	void feedCgi(int events);
	void readCgi();

	void sendResponse(const Response &response);
	void sendError(int status);
	void sendBytes();
	void finishResponse();
	void prepareNextRequest();

	const int _socketFd;
	const ServerConfig &_server;
	const std::string _address;
	const int _serverPort;

	State _state;
	std::time_t _deadline;
	bool _keepAlive;

	std::string _input;
	RequestParser _parser;
	CgiProcess _cgi;
	ResponseSender _sender;
};

#endif
