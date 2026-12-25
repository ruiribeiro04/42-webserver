#include "network/Server.hpp"

#include "network/Socket.hpp"
#include "utils/Text.hpp"

#include <csignal>
#include <iostream>
#include <string>

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

static const std::size_t MAX_CLIENTS = 250;
static const std::size_t MAX_DESCRIPTORS_PER_CLIENT = 3;
static const int POLL_TIMEOUT_MS = 1000;
static const int ACCEPT_PAUSE = 1;

static volatile std::sig_atomic_t g_stopRequested = 0;

static void requestStop(int)
{
	g_stopRequested = 1;
}

static std::string addressToText(const struct sockaddr_in &address)
{
	const unsigned long value = ntohl(address.sin_addr.s_addr);
	const std::string first = toString((value >> 24) & 255) + "." + toString((value >> 16) & 255);
	const std::string last = toString((value >> 8) & 255) + "." + toString(value & 255);

	return first + "." + last;
}

Server::Server(const std::vector<ServerConfig> &configs) : _configs(configs), _acceptPausedUntil(0)
{
}

Server::~Server()
{
	for (std::size_t i = 0; i < _clients.size(); ++i)
		delete _clients[i];
	for (std::size_t i = 0; i < _listeners.size(); ++i)
		close(_listeners[i].fd);
}

void Server::openListeningSockets()
{
	for (std::size_t i = 0; i < _configs.size(); ++i)
	{
		const std::vector<ListenAddress> &addresses = _configs[i].listenAddresses;

		for (std::size_t j = 0; j < addresses.size(); ++j)
			addListeningSocket(addresses[j], _configs[i]);
	}
	reserveMemory();
}

void Server::addListeningSocket(const ListenAddress &address, const ServerConfig &config)
{
	ListeningSocket listener;

	listener.fd = openListeningSocket(address);
	listener.port = address.port;
	listener.config = &config;
	_listeners.push_back(listener);
	std::cout << "listening on http://" << address.toString() << std::endl;
}

void Server::reserveMemory()
{
	const std::size_t entries = _listeners.size() + MAX_CLIENTS * MAX_DESCRIPTORS_PER_CLIENT;

	_clients.reserve(MAX_CLIENTS);
	_pollList.reserve(entries);
	_pollOwners.reserve(entries);
}

void Server::run()
{
	std::signal(SIGINT, requestStop);
	std::signal(SIGTERM, requestStop);
	std::signal(SIGPIPE, SIG_IGN);
	while (!g_stopRequested)
	{
		buildPollList();
		waitForEvents();
		dispatchEvents();
		checkTimeouts();
		deleteClosedClients();
	}
	std::cout << "stopping" << std::endl;
}

void Server::buildPollList()
{
	const int listenerEvents = canAccept() ? POLLIN : 0;

	_pollList.clear();
	_pollOwners.clear();
	for (std::size_t i = 0; i < _listeners.size(); ++i)
		watch(_listeners[i].fd, listenerEvents, NULL);
	for (std::size_t i = 0; i < _clients.size(); ++i)
		watchClient(_clients[i]);
}

bool Server::canAccept() const
{
	return _clients.size() < MAX_CLIENTS && std::time(NULL) >= _acceptPausedUntil;
}

void Server::watchClient(Client *client)
{
	watch(client->socketFd(), client->wantedEvents(), client);
	if (client->cgiInputFd() != -1)
		watch(client->cgiInputFd(), POLLOUT, client);
	if (client->cgiOutputFd() != -1)
		watch(client->cgiOutputFd(), POLLIN, client);
}

void Server::watch(int fd, int events, Client *client)
{
	struct pollfd entry;

	entry.fd = fd;
	entry.events = static_cast<short>(events);
	entry.revents = 0;
	_pollList.push_back(entry);
	_pollOwners.push_back(client);
}

void Server::waitForEvents()
{
	poll(&_pollList[0], _pollList.size(), POLL_TIMEOUT_MS);
}

void Server::dispatchEvents()
{
	for (std::size_t i = 0; i < _pollList.size(); ++i)
	{
		if (_pollList[i].revents == 0)
			continue;
		if (i < _listeners.size())
			acceptClient(_listeners[i]);
		else
			updateClient(*_pollOwners[i], _pollList[i]);
	}
}

void Server::acceptClient(const ListeningSocket &listener)
{
	struct sockaddr_in address;
	struct sockaddr *genericAddress = reinterpret_cast<struct sockaddr *>(&address);
	socklen_t length = sizeof(address);

	if (!canAccept())
		return;

	const int fd = accept(listener.fd, genericAddress, &length);

	if (fd == -1)
	{
		_acceptPausedUntil = std::time(NULL) + ACCEPT_PAUSE;
		return;
	}
	setNonBlocking(fd);
	setCloseOnExec(fd);
	try
	{
		_clients.push_back(new Client(fd, *listener.config, addressToText(address), listener.port));
	}
	catch (const std::exception &error)
	{
		std::cerr << "client refused: " << error.what() << std::endl;
		close(fd);
	}
}

void Server::updateClient(Client &client, const struct pollfd &entry)
{
	if (client.isClosed())
		return;
	try
	{
		client.handleEvents(entry.fd, entry.revents);
	}
	catch (const std::exception &error)
	{
		dropClient(client, error);
	}
}

void Server::dropClient(Client &client, const std::exception &error)
{
	std::cerr << "client dropped: " << error.what() << std::endl;
	client.markClosed();
}

void Server::checkTimeouts()
{
	const std::time_t now = std::time(NULL);

	for (std::size_t i = 0; i < _clients.size(); ++i)
	{
		try
		{
			if (!_clients[i]->isClosed())
				_clients[i]->checkTimeout(now);
		}
		catch (const std::exception &error)
		{
			dropClient(*_clients[i], error);
		}
	}
}

void Server::deleteClosedClients()
{
	std::vector<Client *>::iterator client = _clients.begin();

	while (client != _clients.end())
	{
		if (!(*client)->isClosed())
		{
			++client;
			continue;
		}
		delete *client;
		client = _clients.erase(client);
	}
}
