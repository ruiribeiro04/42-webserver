#include "network/Client.hpp"

#include "cgi/CgiProtocol.hpp"
#include "http/HttpError.hpp"
#include "http/Pages.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

static const int HEAD_TIMEOUT = 10;
static const int BODY_TIMEOUT = 30;
static const int CGI_TIMEOUT = 5;
static const int SEND_TIMEOUT = 60;
static const int HANGUP_TIMEOUT = 2;

static const std::size_t RECEIVE_SIZE = 16 * 1024;

Client::Client(int socketFd, const ServerConfig &server, const std::string &address, int serverPort)
	: _socketFd(socketFd),
	  _server(server),
	  _address(address),
	  _serverPort(serverPort),
	  _keepAlive(false)
{
	enterState(READING_REQUEST, HEAD_TIMEOUT);
}

Client::~Client()
{
	close(_socketFd);
}

int Client::socketFd() const
{
	return _socketFd;
}

int Client::cgiInputFd() const
{
	return _cgi.inputFd();
}

int Client::cgiOutputFd() const
{
	return _cgi.outputFd();
}

int Client::wantedEvents() const
{
	int events = 0;

	if (_state == READING_REQUEST || _state == WAITING_FOR_HANGUP)
		events |= POLLIN;
	if (_sender.hasPendingData())
		events |= POLLOUT;
	return events;
}

std::size_t Client::bufferedBytes() const
{
	return _cgi.output().size() + _sender.bufferedBytes();
}

void Client::markClosed()
{
	_state = CLOSED;
}

bool Client::isClosed() const
{
	return _state == CLOSED;
}

void Client::enterState(State state, int timeoutInSeconds)
{
	_state = state;
	restartTimer(timeoutInSeconds);
}

void Client::restartTimer(int timeoutInSeconds)
{
	_deadline = std::time(NULL) + timeoutInSeconds;
}

const Location &Client::location() const
{
	return _server.findLocation(_parser.request().path);
}

void Client::handleEvents(int fd, int events)
{
	try
	{
		if (fd == _socketFd)
			handleSocket(events);
		else if (fd == _cgi.inputFd())
			feedCgi(events);
		else if (fd == _cgi.outputFd())
			readCgi();
	}
	catch (const HttpError &error)
	{
		sendError(error.status());
	}
}

void Client::checkTimeout(std::time_t now)
{
	const bool requestStarted = !_input.empty() || _parser.isHeadComplete();

	if (now < _deadline)
		return;
	if (_state == RUNNING_CGI)
		sendError(504);
	else if (_state == READING_REQUEST && requestStarted)
		sendError(408);
	else
		markClosed();
}

void Client::handleSocket(int events)
{
	if (events & POLLIN)
		receiveBytes();
	else if (events & (POLLHUP | POLLERR))
		markClosed();
	if (!isClosed() && (events & POLLOUT))
		sendBytes();
}

void Client::receiveBytes()
{
	char buffer[RECEIVE_SIZE];
	const ssize_t count = recv(_socketFd, buffer, sizeof(buffer), 0);

	if (count <= 0)
		markClosed();
	else if (_state == READING_REQUEST)
	{
		_input.append(buffer, static_cast<std::size_t>(count));
		parseInput();
	}
}

void Client::parseInput()
{
	if (!_parser.isHeadComplete())
	{
		if (!_parser.parseHead(_input))
			return;
		acceptHead();
	}
	restartTimer(BODY_TIMEOUT);
	if (_parser.parseBody(_input))
		handleRequest();
}

void Client::acceptHead()
{
	_parser.applyBodyLimit(location().maxBodySize);
	if (_parser.request().waitsForContinue())
		_sender.addText("HTTP/1.1 100 Continue\r\n\r\n");
}

void Client::handleRequest()
{
	const RequestHandler handler(_parser.request(), _server, location());

	_keepAlive = _parser.request().wantsKeepAlive();
	if (handler.isCgi())
		startCgi(handler);
	else
		sendResponse(handler.handle());
}

void Client::startCgi(const RequestHandler &handler)
{
	const std::string &script = handler.filePath();

	if (!isRegularFile(script))
		throw HttpError(404);
	_cgi.start(handler.interpreter(), script,
		buildCgiEnvironment(_parser.request(), script, _address, _serverPort));
	enterState(RUNNING_CGI, CGI_TIMEOUT);
}

void Client::feedCgi(int events)
{
	if (events & POLLOUT)
		_cgi.writeInput(_parser.request().body);
	else
		_cgi.closeInput();
}

void Client::readCgi()
{
	if (_cgi.readOutput())
		return;

	const Response response = parseCgiOutput(_cgi.output());

	_cgi.stop();
	sendResponse(response);
}

void Client::sendResponse(const Response &response)
{
	const bool withBody = (_parser.request().method != "HEAD");

	_sender.addResponse(response, _keepAlive, withBody);
	enterState(SENDING_RESPONSE, SEND_TIMEOUT);
}

void Client::sendError(int status)
{
	_cgi.stop();
	sendResponse(makeErrorResponse(status, _server, location()));
}

void Client::sendBytes()
{
	if (!_sender.sendSome(_socketFd))
	{
		markClosed();
		return;
	}
	if (_state != SENDING_RESPONSE)
		return;
	restartTimer(SEND_TIMEOUT);
	if (!_sender.hasPendingData())
		finishResponse();
}

void Client::finishResponse()
{
	if (_keepAlive)
	{
		prepareNextRequest();
		parseInput();
		return;
	}
	shutdown(_socketFd, SHUT_WR);
	enterState(WAITING_FOR_HANGUP, HANGUP_TIMEOUT);
}

void Client::prepareNextRequest()
{
	_keepAlive = false;
	_parser.reset();
	enterState(READING_REQUEST, HEAD_TIMEOUT);
}
