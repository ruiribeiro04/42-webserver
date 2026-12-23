#include "Server.hpp"
#include "Clock.hpp"
#include "Error.hpp"
#include "HttpError.hpp"
#include "HttpStatus.hpp"
#include "Location.hpp"
#include "Logger.hpp"
#include "Request.hpp"
#include "Signals.hpp"
#include "Str.hpp"

# include <cerrno>
# include <climits>
# include <string>

const int	Server::POLL_TIMEOUT_MS = 200;

// Phase 4 responses are minimal: the parser owns the protocol, the response
// engine (phase 5) replaces both builders with the real router and error
// pages. The wire format is already final, so tests can assert on it.
static std::string	buildResponse(unsigned status, const std::string &body,
	bool keepAlive, const std::string &contentType)
{
	std::string	response("HTTP/1.1 ");

	response += Str::fromUnsigned(static_cast<unsigned long>(status));
	response += " ";
	response += HttpStatus::reason(status);
	response += "\r\nContent-Type: ";
	response += contentType;
	response += "\r\nContent-Length: ";
	response += Str::fromUnsigned(static_cast<unsigned long>(body.size()));
	response += "\r\nConnection: ";
	response += keepAlive ? "keep-alive" : "close";
	response += "\r\n\r\n";
	response += body;
	return (response);
}

static std::string	placeholderResponse(bool keepAlive)
{
	return (buildResponse(HttpStatus::HTTP_OK, "webserv placeholder\n",
			keepAlive, "text/plain"));
}

static std::string	errorResponse(unsigned status)
{
	std::string	body(Str::fromUnsigned(static_cast<unsigned long>(status)));

	body += " ";
	body += HttpStatus::reason(status);
	body += "\n";
	return (buildResponse(status, body, false, "text/plain"));
}

Server::Server(const Config &config)
	: _config(config), _poll(), _listenerCount(0), _clientSlots(),
	_clientCount(0), _signalFd(-1), _stop(false)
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
				Logger::error("accept: out of file descriptors");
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
			Logger::warn("connection dropped: client limit reached");
			continue;
		}
		std::string	peer = peerHost;

		if (!peer.empty())
		{
			peer += ":";
			peer += Str::fromUnsigned(static_cast<unsigned long>(peerPort));
		}
		_clients[slot].open(accepted, _owners[listener], peer, now);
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
		closeClient(slot);
		return (false);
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
		dispatch(client, now);
		return (true);
	}
	return (true);
}

void	Server::handleWritable(std::size_t slot, std::size_t now)
{
	Client	&client = _clients[slot];

	client.flush();
	if (!client.output().empty())
	{
		return;
	}
	if (client.state() == Client::CLOSING)
	{
		closeClient(slot);
		return;
	}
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

// Phase 4 placeholder: a complete request gets a fixed 200. The router and the
// real handlers replace this in phase 5.
void	Server::dispatch(Client &client, std::size_t now)
{
	const Request	&request = client.parser().request();

	Logger::debug(request.method() + " " + request.target() + " from "
		+ client.peer());
	client.setKeepAlive(request.keepAlive());
	client.output().append(placeholderResponse(request.keepAlive()));
	client.setState(Client::WRITING, now);
	_poll.setEvents(client.fd(), PollSet::WRITABLE);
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

	_poll.remove(fd);
	_clientSlots.erase(fd);
	client.close();
	--_clientCount;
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
