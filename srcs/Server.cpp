#include "Server.hpp"
#include "Clock.hpp"
#include "Error.hpp"
#include "Logger.hpp"
#include "Signals.hpp"
#include "Str.hpp"

# include <cerrno>
# include <climits>
# include <string>

const int	Server::POLL_TIMEOUT_MS = 200;

static const std::size_t	HEAD_LIMIT = 8UL * 1024UL;

static std::string	placeholderResponse(void)
{
	static const char	BODY[] = "webserv placeholder\n";
	std::string			response("HTTP/1.1 200 OK\r\n");

	response += "Content-Type: text/plain\r\n";
	response += "Content-Length: ";
	response += Str::fromUnsigned(static_cast<unsigned long>(sizeof(BODY) - 1));
	response += "\r\nConnection: close\r\n\r\n";
	response += BODY;
	return (response);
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

	if (!client.readSocket())
	{
		closeClient(slot);
		return (false);
	}
	if (client.state() != Client::READING_REQUEST)
	{
		return (true);
	}

	std::size_t	position = 0;

	if (client.input().find("\r\n\r\n", 0, position))
	{
		dispatch(client, now);
		_poll.setEvents(client.fd(), PollSet::WRITABLE);
		return (true);
	}
	if (client.input().size() > HEAD_LIMIT)
	{
		closeClient(slot);
		return (false);
	}
	return (true);
}

void	Server::handleWritable(std::size_t slot, std::size_t now)
{
	(void)now;
	Client	&client = _clients[slot];

	client.flush();
	if (client.output().empty())
	{
		closeClient(slot);
	}
}

// Phase 3 placeholder: any complete request head gets a fixed 200 response
// and the connection closes. The real router replaces this in phase 5.
void	Server::dispatch(Client &client, std::size_t now)
{
	client.output().append(placeholderResponse());
	client.setState(Client::WRITING, now);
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
		if (_clients[slot].isOpen() && _clients[slot].timedOut(now))
		{
			Logger::debug("closing timed out client "
				+ _clients[slot].peer());
			closeClient(slot);
		}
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
