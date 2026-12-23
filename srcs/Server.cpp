#include "Server.hpp"
#include "Clock.hpp"
#include "Error.hpp"
#include "HttpError.hpp"
#include "HttpMethod.hpp"
#include "HttpStatus.hpp"
#include "Location.hpp"
#include "Logger.hpp"
#include "Request.hpp"
#include "Response.hpp"
#include "Signals.hpp"
#include "StaticHandler.hpp"
#include "Str.hpp"

# include <cerrno>
# include <climits>
# include <exception>
# include <string>

const int	Server::POLL_TIMEOUT_MS = 200;

static const std::size_t	FILE_BUDGET = 64UL * 1024UL;
static const std::size_t	CGI_HIGH_WATER = 256UL * 1024UL;
static const std::size_t	CGI_LOW_WATER = 64UL * 1024UL;

static std::string	hexOf(std::size_t value)
{
	static const char	HEX[] = "0123456789abcdef";
	std::string			digits;

	if (value == 0)
	{
		return ("0");
	}
	while (value != 0)
	{
		digits.insert(digits.begin(), HEX[value % 16U]);
		value /= 16U;
	}
	return (digits);
}

static void	appendChunk(Buffer &output, const std::string &data)
{
	if (data.empty())
	{
		return;
	}
	output.append(hexOf(data.size()));
	output.append("\r\n");
	output.append(data);
	output.append("\r\n");
}

// Parser and early error replies before a handler runs (bad request, timeout,
// body too large). The handler/response engine produces every other reply.
static std::string	errorResponse(unsigned status)
{
	Response	response(status);
	std::string	body(Str::fromUnsigned(static_cast<unsigned long>(status)));

	body += " ";
	body += HttpStatus::reason(status);
	body += "\n";
	response.setHeader("Content-Type", "text/plain");
	response.setBody(body);
	response.setKeepAlive(false);
	return (response.serialize());
}

Server::Server(const Config &config)
	: _config(config), _poll(), _listenerCount(0), _clientSlots(),
	_cgiInputs(), _cgiOutputs(), _clientCount(0), _signalFd(-1), _stop(false),
	_acceptPaused(false)
{
}

Server::~Server(void)
{
}

void	Server::open(void)
{
	if (_listenerCount != 0)
	{
		throw Error("Server::open: already open");
	}
	openListeners();
	Signals::install();
	_signalFd = Signals::readFd();
	if (_signalFd >= 0)
	{
		_poll.add(_signalFd, PollSet::READABLE);
	}
}

void	Server::openListeners(void)
{
	for (std::size_t index = 0; index < _config.size(); ++index)
	{
		const ServerConfig	&server = _config.serverAt(index);

		for (std::size_t position = 0; position < server.listens().size();
			++position)
		{
			if (_listenerCount >= SERVER_MAX_LISTENERS)
			{
				throw Error("too many listen directives");
			}
			_listeners[_listenerCount].open(server.listens()[position]);
			_owners[_listenerCount] = &server;
			_poll.add(_listeners[_listenerCount].fd(), PollSet::READABLE);
			Logger::info("listening on "
				+ _listeners[_listenerCount].address().toString());
			++_listenerCount;
		}
	}
	if (_listenerCount == 0)
	{
		throw Error("configuration has no listener");
	}
}

void	Server::run(void)
{
	Logger::info("event loop started");
	while (step(POLL_TIMEOUT_MS))
	{
	}
	Logger::info("shutting down");
}

bool	Server::step(int timeoutMilliseconds)
{
	return (step(timeoutMilliseconds, Clock::nowMs()));
}

bool	Server::step(int timeoutMilliseconds, std::size_t now)
{
	if (_stop || Signals::shutdownRequested())
	{
		_stop = true;
		return (false);
	}

	const std::size_t	ready = _poll.wait(nextTimeout(timeoutMilliseconds,
				now));

	for (std::size_t index = 0; index < ready && !_stop; ++index)
	{
		// A previous handler may have closed a descriptor that the kernel
		// reused for a later connection; the snapshot generation rejects it.
		if (!_poll.isCurrent(index))
		{
			continue;
		}
		const int	fd = _poll.readyFd(index);

		if (fd == _signalFd)
		{
			_stop = true;
			continue;
		}
		const int	listener = findListener(fd);

		if (listener >= 0)
		{
			handleAccept(static_cast<std::size_t>(listener), now);
			continue;
		}

		const std::map<int, std::size_t>::const_iterator	cgiOutput =
			_cgiOutputs.find(fd);

		if (cgiOutput != _cgiOutputs.end())
		{
			if (_clients[cgiOutput->second].isOpen())
			{
				handleCgiOutput(cgiOutput->second, now);
			}
			continue;
		}
		const std::map<int, std::size_t>::const_iterator	cgiInput =
			_cgiInputs.find(fd);

		if (cgiInput != _cgiInputs.end())
		{
			if (_clients[cgiInput->second].isOpen())
			{
				handleCgiInput(cgiInput->second, now);
			}
			continue;
		}
		const std::map<int, std::size_t>::const_iterator	found =
			_clientSlots.find(fd);

		if (found == _clientSlots.end())
		{
			continue;
		}
		const std::size_t	slot = found->second;

		if (!_clients[slot].isOpen())
		{
			continue;
		}
		if (_poll.hasError(index) || _poll.isInvalid(index)
			|| _poll.isHangup(index))
		{
			closeClient(slot);
			continue;
		}
		if (_poll.isReadable(index) && !handleReadable(slot, now))
		{
			continue;
		}
		if (_clients[slot].isOpen() && _poll.isWritable(index))
		{
			handleWritable(slot, now);
		}
	}
	expireClients(now);
	return (!_stop);
}

void	Server::stop(void)
{
	_stop = true;
}

bool	Server::stopped(void) const
{
	return (_stop || Signals::shutdownRequested());
}

std::size_t	Server::listenerCount(void) const
{
	return (_listenerCount);
}

int	Server::listenerPort(std::size_t index) const
{
	if (index >= _listenerCount)
	{
		throw Error("Server::listenerPort: index out of range");
	}
	return (_listeners[index].port());
}

std::size_t	Server::clientCount(void) const
{
	return (_clientCount);
}

void	Server::pauseListeners(void)
{
	for (std::size_t index = 0; index < _listenerCount; ++index)
	{
		_poll.setEvents(_listeners[index].fd(), 0);
	}
	_acceptPaused = true;
}

void	Server::resumeListeners(void)
{
	for (std::size_t index = 0; index < _listenerCount; ++index)
	{
		_poll.setEvents(_listeners[index].fd(), PollSet::READABLE);
	}
	_acceptPaused = false;
}

void	Server::handleAccept(std::size_t listener, std::size_t now)
{
	for (;;)
	{
		Socket		accepted;
		std::string	peerHost;
		int			peerPort = 0;

		try
		{
			_listeners[listener].accept(accepted, peerHost, peerPort);
		}
		catch (const SystemError &error)
		{
			if (error.errorNumber() == EMFILE
				|| error.errorNumber() == ENFILE)
			{
				// The listener would stay readable and spin; stop watching it
				// until a client closes and frees a descriptor.
				Logger::error("accept: out of file descriptors");
				pauseListeners();
			}
			else
			{
				Logger::warn(std::string("accept: ") + error.what());
			}
			return;
		}
		if (!accepted.valid())
		{
			return;
		}
		const std::size_t	slot = freeClientSlot();

		if (slot == SERVER_MAX_CLIENTS)
		{
			Logger::warn("accept paused: client limit reached");
			pauseListeners();
			return;
		}
		std::string	peer = peerHost;

		if (!peer.empty())
		{
			peer += ":";
			peer += Str::fromUnsigned(static_cast<unsigned long>(peerPort));
		}
		_clients[slot].open(accepted, _owners[listener], peer, now, peerHost,
			_listeners[listener].port(), peerPort);
		const int	fd = _clients[slot].fd();

		try
		{
			_clientSlots[fd] = slot;
			_poll.add(fd, PollSet::READABLE);
		}
		catch (...)
		{
			_clientSlots.erase(fd);
			_clients[slot].close();
			throw;
		}
		++_clientCount;
		Logger::debug("accepted " + peer);
	}
}

bool	Server::handleReadable(std::size_t slot, std::size_t now)
{
	Client	&client = _clients[slot];

	// While a response is being written the parser is not consuming input, so
	// there is nothing useful to read; poll() already told us about HUP/errors.
	if (client.state() != Client::READING_REQUEST
		&& client.state() != Client::READING_BODY)
	{
		return (true);
	}
	if (!client.readSocket())
	{
		if (client.inputLimitHit())
		{
			respondError(slot, HttpStatus::HTTP_CONTENT_TOO_LARGE, now);
		}
		else
		{
			closeClient(slot);
		}
		return (false);
	}
	if (client.state() == Client::READING_BODY)
	{
		// The body deadline measures a stall, not the total upload time.
		client.setState(Client::READING_BODY, now);
	}
	return (processInput(slot, now));
}

bool	Server::processInput(std::size_t slot, std::size_t now)
{
	Client	&client = _clients[slot];

	while (client.isOpen()
		&& (client.state() == Client::READING_REQUEST
			|| client.state() == Client::READING_BODY))
	{
		try
		{
			RequestParser	&parser = client.parser();

			if (!parser.headComplete())
			{
				if (!parser.consumeHead(client.input()))
				{
					return (true);
				}
				const Location	&location =
					client.server()->matchLocation(parser.uri().path());

				parser.setBodyLimit(location.clientMaxBodySize());
				if (!parser.chunked()
					&& parser.contentLength() > parser.bodyLimit())
				{
					throw HttpError(HttpStatus::HTTP_CONTENT_TOO_LARGE,
						"request body is larger than "
						"client_max_body_size");
				}
				if (parser.expectsContinue())
				{
					client.output().append("HTTP/1.1 100 Continue\r\n\r\n");
					_poll.setEvents(client.fd(),
						PollSet::READABLE | PollSet::WRITABLE);
				}
			}
			if (!parser.consumeBody(client.input()))
			{
				client.setState(Client::READING_BODY, now);
				return (true);
			}
			// A handler failure (malformed multipart, disk error, ...) is a
			// per-request event: the connection goes away, the server does not.
			dispatch(slot, now);
			return (true);
		}
		catch (const HttpError &error)
		{
			respondError(slot, error.status(), now);
			return (false);
		}
		catch (const Error &error)
		{
			Logger::error(std::string("request failed: ") + error.what());
			respondError(slot, HttpStatus::HTTP_INTERNAL_SERVER_ERROR, now);
			return (false);
		}
		catch (const std::exception &error)
		{
			Logger::error(std::string("request failed: ") + error.what());
			respondError(slot, HttpStatus::HTTP_INTERNAL_SERVER_ERROR, now);
			return (false);
		}
		catch (...)
		{
			Logger::error("request failed: unknown exception");
			respondError(slot, HttpStatus::HTTP_INTERNAL_SERVER_ERROR, now);
			return (false);
		}
	}
	return (true);
}

void	Server::handleWritable(std::size_t slot, std::size_t now)
{
	try
	{
		handleWritableOnce(slot, now);
	}
	catch (const Error &error)
	{
		Logger::error(std::string("write failed: ") + error.what());
		closeClient(slot);
	}
	catch (const std::exception &error)
	{
		Logger::error(std::string("write failed: ") + error.what());
		closeClient(slot);
	}
	catch (...)
	{
		Logger::error("write failed: unknown exception");
		closeClient(slot);
	}
}

void	Server::handleWritableOnce(std::size_t slot, std::size_t now)
{
	Client	&client = _clients[slot];
	const std::size_t	written = client.flush();

	if (client.writeFailed())
	{
		Logger::warn("client write failed: " + client.peer());
		closeClient(slot);
		return;
	}
	if (written != 0 && client.state() == Client::WRITING)
	{
		// Progress extends the write deadline; only a stalled client expires.
		client.setState(Client::WRITING, now);
	}
	if (!client.output().empty())
	{
		return;
	}
	if (client.state() == Client::CGI_RUNNING)
	{
		// The script keeps producing; resume its stdout once the client has
		// drained enough of the queue. With nothing to write the client
		// socket watches only hangup, so poll() cannot spin on it.
		_poll.setEvents(client.fd(), 0);
		if (client.cgiPaused() && client.output().size() <= CGI_LOW_WATER)
		{
			const int	fd = client.cgi().outputFd();

			if (fd >= 0)
			{
				_poll.setEvents(fd, PollSet::READABLE);
				client.setCgiPaused(false);
			}
		}
		return;
	}
	if (client.state() == Client::CLOSING)
	{
		closeClient(slot);
		return;
	}
	if (client.hasFile())
	{
		const bool	more = client.streamFile(FILE_BUDGET);

		if (more || !client.output().empty())
		{
			return;
		}
	}
	finishResponse(slot, now);
}

void	Server::finishResponse(std::size_t slot, std::size_t now)
{
	Client	&client = _clients[slot];

	if (client.state() == Client::READING_BODY)
	{
		_poll.setEvents(client.fd(), PollSet::READABLE);
		(void)processInput(slot, now);
		return;
	}
	if (client.state() == Client::WRITING && client.keepAlive())
	{
		client.parser().reset();
		client.setKeepAlive(false);
		client.setState(Client::READING_REQUEST, now);
		_poll.setEvents(client.fd(), PollSet::READABLE);
		(void)processInput(slot, now);
		return;
	}
	closeClient(slot);
}

void	Server::dispatch(std::size_t slot, std::size_t now)
{
	Client				&client = _clients[slot];
	const Request		&request = client.parser().request();
	const ServerConfig	*server = client.server();
	const Location		&location = server->matchLocation(
			request.uri().path());
	StaticHandler		handler;
	Response			response;
	File				file;
	StaticHandler::CgiTarget	cgi;
	const StaticHandler::Outcome	outcome = handler.handle(request, *server,
			location, response, file, &cgi);
	const bool			headOnly =
		request.methodMask() == HttpMethod::HEAD;
	const bool			keepAlive = request.keepAlive();

	Logger::debug(request.method() + " " + request.target() + " -> "
		+ Str::fromUnsigned(
			static_cast<unsigned long>(response.status())) + " ("
		+ client.peer() + ")");
	if (outcome == StaticHandler::CGI)
	{
		startCgi(slot, cgi.scriptPath, cgi.scriptName, cgi.interpreter, now);
		return;
	}
	response.setKeepAlive(keepAlive);
	response.setHeadOnly(headOnly);
	client.setKeepAlive(keepAlive);
	if (outcome == StaticHandler::STREAM && !headOnly)
	{
		client.output().append(response.head());
		client.startFile(file, file.size());
	}
	else
	{
		file.close();
		client.output().append(response.serialize());
	}
	client.setState(Client::WRITING, now);
	_poll.setEvents(client.fd(), PollSet::WRITABLE);
}

void	Server::startCgi(std::size_t slot, const std::string &scriptPath,
	const std::string &scriptName, const std::string &interpreter,
	std::size_t now)
{
	Client					&client = _clients[slot];
	const Request			&request = client.parser().request();
	const Location			&location = client.server()->matchLocation(
			request.uri().path());

	// A Client slot is reused across keep-alive exchanges: every CGI-scoped
	// flag must start from a clean state or the next head is never sent.
	client.setCgiHeadSent(false);
	client.setCgiPaused(false);
	client.setCgiFraming(Client::CGI_CHUNKED);
	try
	{
		client.cgi().start(request, location, scriptPath, scriptName,
			interpreter, client.peerHost(), client.peerPort(),
			client.localPort());
	}
	catch (const Error &error)
	{
		Logger::error(std::string("CGI start failed: ") + error.what());
		cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
		return;
	}
	if (client.cgi().malformed() || client.cgi().outputFd() < 0)
	{
		Logger::warn("CGI start left no usable process");
		cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
		return;
	}
	client.setCgiHeadOnly(request.methodMask() == HttpMethod::HEAD);
	client.setKeepAlive(request.keepAlive());
	(void)client.cgi().pumpInput();
	const int	input = client.cgi().inputFd();
	const int	output = client.cgi().outputFd();

	if (input >= 0)
	{
		_cgiInputs[input] = slot;
		_poll.add(input, PollSet::WRITABLE);
	}
	_cgiOutputs[output] = slot;
	_poll.add(output, PollSet::READABLE);
	client.setState(Client::CGI_RUNNING, now);
	// Watch only hangup/errors on the client socket while the script runs.
	_poll.setEvents(client.fd(), 0);
	Logger::debug("CGI " + scriptPath + " started");
}

void	Server::handleCgiInput(std::size_t slot, std::size_t now)
{
	Client		&client = _clients[slot];
	CgiHandler	&cgi = client.cgi();
	const int	fd = cgi.inputFd();

	if (fd < 0)
	{
		return;
	}
	if (!cgi.pumpInput())
	{
		_poll.remove(fd);
		_cgiInputs.erase(fd);
		if (!cgi.inputError())
		{
			return;
		}
		Logger::warn("CGI input failed");
		if (client.cgiHeadSent())
		{
			closeClient(slot);
		}
		else
		{
			cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
		}
	}
}

void	Server::handleCgiOutput(std::size_t slot, std::size_t now)
{
	Client		&client = _clients[slot];
	CgiHandler	&cgi = client.cgi();
	std::string	body;
	const bool	read = cgi.readOutput(body);

	if (cgi.outputError())
	{
		Logger::warn("CGI output failed");
		if (client.cgiHeadSent())
		{
			closeClient(slot);
		}
		else
		{
			cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
		}
		return;
	}
	if (cgi.malformed())
	{
		Logger::warn("CGI produced malformed headers");
		if (client.cgiHeadSent())
		{
			closeClient(slot);
		}
		else
		{
			cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
		}
		return;
	}
	if (cgi.headersReady() && !client.cgiHeadSent())
	{
		queueCgiHead(slot);
		if (client.cgiHeadOnly() || !HttpStatus::hasBody(cgi.status()))
		{
			unregisterCgi(slot);
			cgi.stop();
			client.setState(Client::WRITING, now);
			_poll.setEvents(client.fd(), PollSet::WRITABLE);
			return;
		}
	}
	if (!body.empty() && !client.cgiHeadOnly())
	{
		if (client.cgiFraming() == Client::CGI_CHUNKED)
		{
			appendChunk(client.output(), body);
		}
		else
		{
			client.output().append(body);
		}
	}
	if (!read)
	{
		if (!client.cgiHeadSent())
		{
			Logger::warn("CGI ended without a header block");
			cgiFailure(slot, HttpStatus::HTTP_BAD_GATEWAY, now);
			return;
		}
		finishCgi(slot, now);
		return;
	}
	if (client.cgiFraming() == Client::CGI_LENGTH
		&& cgi.contentRemaining() == 0)
	{
		finishCgi(slot, now);
		return;
	}
	if (!client.output().empty())
	{
		_poll.setEvents(client.fd(), PollSet::WRITABLE);
	}
	if (client.output().size() >= CGI_HIGH_WATER)
	{
		const int	fd = cgi.outputFd();

		if (fd >= 0)
		{
			_poll.setEvents(fd, 0);
			client.setCgiPaused(true);
		}
	}
}

void	Server::queueCgiHead(std::size_t slot)
{
	Client		&client = _clients[slot];
	CgiHandler	&cgi = client.cgi();
	Response	response(cgi.status());
	const bool	http11 = client.parser().majorVersion() == 1
		&& client.parser().minorVersion() == 1;

	// Duplicates (Set-Cookie in particular) must survive: add, not set.
	for (std::size_t index = 0; index < cgi.headers().size(); ++index)
	{
		response.addHeader(cgi.headers().nameAt(index),
			cgi.headers().valueAt(index));
	}
	if (HttpStatus::hasBody(cgi.status()))
	{
		if (cgi.hasContentLength())
		{
			response.setHeader("Content-Length",
				Str::fromUnsigned(cgi.contentLength()));
			client.setCgiFraming(Client::CGI_LENGTH);
		}
		else if (http11)
		{
			response.setHeader("Transfer-Encoding", "chunked");
			client.setCgiFraming(Client::CGI_CHUNKED);
		}
		else
		{
			// HTTP/1.0 has no chunked coding: the body is delimited by EOF,
			// so the response must close the connection.
			client.setKeepAlive(false);
			client.setCgiFraming(Client::CGI_RAW);
			response.setFrameless(true);
		}
	}
	response.setKeepAlive(client.keepAlive());
	response.setHeadOnly(client.cgiHeadOnly());
	client.output().append(response.head());
	client.setCgiHeadSent(true);
}

void	Server::finishCgi(std::size_t slot, std::size_t now)
{
	Client		&client = _clients[slot];
	CgiHandler	&cgi = client.cgi();
	const bool	hasBody = HttpStatus::hasBody(cgi.status());
	const bool	chunked = client.cgiFraming() == Client::CGI_CHUNKED;
	const bool	truncated = cgi.hasContentLength()
		&& cgi.contentRemaining() != 0;

	unregisterCgi(slot);
	cgi.stop();
	if (hasBody && !client.cgiHeadOnly() && chunked && !truncated)
	{
		client.output().append("0\r\n\r\n");
	}
	if (truncated)
	{
		// The script promised more bytes than it delivered. The response
		// cannot be completed, so close after the queued output.
		Logger::warn("CGI ended before its Content-Length");
		client.setKeepAlive(false);
		client.setState(Client::CLOSING, now);
	}
	else
	{
		client.setState(Client::WRITING, now);
	}
	_poll.setEvents(client.fd(), PollSet::WRITABLE);
}

void	Server::unregisterCgi(std::size_t slot)
{
	CgiHandler	&cgi = _clients[slot].cgi();
	const int	input = cgi.inputFd();
	const int	output = cgi.outputFd();

	if (input >= 0)
	{
		_poll.remove(input);
		_cgiInputs.erase(input);
	}
	if (output >= 0)
	{
		_poll.remove(output);
		_cgiOutputs.erase(output);
	}
}

void	Server::cgiFailure(std::size_t slot, unsigned status, std::size_t now)
{
	Logger::warn("CGI failed: " + Str::fromUnsigned(
			static_cast<unsigned long>(status)));
	unregisterCgi(slot);
	_clients[slot].cgi().stop();
	respondError(slot, status, now);
}

void	Server::respondError(std::size_t slot, unsigned status,
	std::size_t now)
{
	Client	&client = _clients[slot];

	if (!client.isOpen())
	{
		return;
	}
	Logger::debug("sending " + Str::fromUnsigned(
			static_cast<unsigned long>(status)) + " to " + client.peer());
	client.output().append(errorResponse(status));
	client.setKeepAlive(false);
	// Errors close the connection: the parser state cannot be trusted.
	client.setState(Client::CLOSING, now);
	_poll.setEvents(client.fd(), PollSet::WRITABLE);
}

void	Server::closeClient(std::size_t slot)
{
	Client	&client = _clients[slot];

	if (!client.isOpen())
	{
		return;
	}
	const int	fd = client.fd();

	unregisterCgi(slot);
	_poll.remove(fd);
	_clientSlots.erase(fd);
	client.close();
	--_clientCount;
	if (_acceptPaused)
	{
		resumeListeners();
	}
}

void	Server::expireClients(std::size_t now)
{
	for (std::size_t slot = 0; slot < SERVER_MAX_CLIENTS; ++slot)
	{
		Client	&client = _clients[slot];

		if (!client.isOpen() || !client.timedOut(now))
		{
			continue;
		}
		Logger::debug("client timed out: " + client.peer());
		if (client.state() == Client::CGI_RUNNING)
		{
			const bool	sent = client.cgiHeadSent();

			unregisterCgi(slot);
			client.cgi().stop();
			if (sent)
			{
				closeClient(slot);
			}
			else
			{
				respondError(slot, HttpStatus::HTTP_GATEWAY_TIMEOUT, now);
			}
			continue;
		}
		if (client.state() == Client::READING_REQUEST
			|| client.state() == Client::READING_BODY)
		{
			respondError(slot, HttpStatus::HTTP_REQUEST_TIMEOUT, now);
			continue;
		}
		closeClient(slot);
	}
}

std::size_t	Server::freeClientSlot(void) const
{
	for (std::size_t slot = 0; slot < SERVER_MAX_CLIENTS; ++slot)
	{
		if (!_clients[slot].isOpen())
		{
			return (slot);
		}
	}
	return (SERVER_MAX_CLIENTS);
}

int	Server::findListener(int fd) const
{
	for (std::size_t index = 0; index < _listenerCount; ++index)
	{
		if (_listeners[index].fd() == fd)
		{
			return (static_cast<int>(index));
		}
	}
	return (-1);
}

int	Server::nextTimeout(int limit, std::size_t now) const
{
	bool		hasDeadline = false;
	std::size_t	earliest = 0;

	for (std::size_t slot = 0; slot < SERVER_MAX_CLIENTS; ++slot)
	{
		if (!_clients[slot].isOpen())
		{
			continue;
		}
		const std::size_t	deadline = _clients[slot].deadline();

		if (!hasDeadline || deadline < earliest)
		{
			earliest = deadline;
			hasDeadline = true;
		}
	}

	std::size_t	bound = now + static_cast<std::size_t>(
			limit < 0 ? POLL_TIMEOUT_MS : limit);

	if (hasDeadline && earliest < bound)
	{
		bound = earliest;
	}
	if (bound <= now)
	{
		return (0);
	}
	const std::size_t	delta = bound - now;

	if (delta > static_cast<std::size_t>(INT_MAX))
	{
		return (INT_MAX);
	}
	return (static_cast<int>(delta));
}
