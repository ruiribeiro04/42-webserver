#ifndef SERVER_HPP
#define SERVER_HPP

#include "config/ServerConfig.hpp"
#include "network/Client.hpp"

#include <cstddef>
#include <ctime>
#include <exception>
#include <vector>

#include <poll.h>

class Server
{
public:
	explicit Server(const std::vector<ServerConfig> &configs);
	~Server();

	void openListeningSockets();
	void run();

private:
	struct ListeningSocket
	{
		int fd;
		int port;
		const ServerConfig *config;
	};

	Server(const Server &other);
	Server &operator=(const Server &other);

	void addListeningSocket(const ListenAddress &address, const ServerConfig &config);
	void reserveMemory();

	void buildPollList();
	void watchClient(Client *client, bool canReadCgi);
	void watch(int fd, int events, Client *client);
	bool canAccept() const;

	bool waitForEvents();
	void recoverFromPollError();
	void dispatchEvents();
	void acceptClient(const ListeningSocket &listener);
	void updateClient(Client &client, const struct pollfd &entry);
	void dropClient(Client &client, const std::exception &error);

	void checkTimeouts();
	void deleteClosedClients();

	const std::vector<ServerConfig> &_configs;
	std::vector<ListeningSocket> _listeners;
	std::vector<Client *> _clients;
	std::time_t _acceptPausedUntil;

	std::vector<struct pollfd> _pollList;
	std::vector<Client *> _pollOwners;
};

#endif
