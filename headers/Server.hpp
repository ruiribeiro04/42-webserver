#ifndef WEBSERV_SERVER_HPP
# define WEBSERV_SERVER_HPP

# include <cstddef>
# include <map>

# include "Client.hpp"
# include "Config.hpp"
# include "Listener.hpp"
# include "PollSet.hpp"

// Fixed capacities. C++98 has no move semantics, so owning, non-copyable
// objects cannot live in standard containers without heap ownership; slots
// keep the server free of new/delete. Internal linkage is fine: every
// translation unit gets the same constants.
static const std::size_t	SERVER_MAX_LISTENERS = 64;
static const std::size_t	SERVER_MAX_CLIENTS = 1024;

// The event loop: one poll() drives every listener and client, a self-pipe
// carries SIGINT/SIGTERM, and every connection has a deadline.
class Server
{
public:
	static const int			POLL_TIMEOUT_MS;

	explicit Server(const Config &config);
	~Server(void);

	// Binds every configured address and installs the signal handlers.
	// Throws Error when a listener cannot be created (taken port, bad host).
	void	open(void);

	// Runs until a signal or stop(). open() must have succeeded first.
	void	run(void);

	// One loop iteration. The overload with an explicit `now` lets tests
	// simulate time without sleeping. Returns false when shutting down.
	bool	step(int timeoutMilliseconds);
	bool	step(int timeoutMilliseconds, std::size_t now);

	void	stop(void);
	bool	stopped(void) const;

	std::size_t	listenerCount(void) const;
	int			listenerPort(std::size_t index) const;
	std::size_t	clientCount(void) const;

private:
	Server(void);
	Server(const Server &other);
	Server &operator=(const Server &other);

	void	openListeners(void);
	void	pauseListeners(void);
	void	resumeListeners(void);
	void	handleAccept(std::size_t listener, std::size_t now);
	// Returns false when the client was closed while reading.
	bool	handleReadable(std::size_t slot, std::size_t now);
	void	handleWritable(std::size_t slot, std::size_t now);
	void	handleWritableOnce(std::size_t slot, std::size_t now);
	void	finishResponse(std::size_t slot, std::size_t now);

	// Feeds buffered bytes through the parser until the request needs more
	// input, a response is queued, or the connection fails.
	bool	processInput(std::size_t slot, std::size_t now);
	void	dispatch(std::size_t slot, std::size_t now);
	void	respondError(std::size_t slot, unsigned status, std::size_t now);
	void	closeClient(std::size_t slot);

	void	startCgi(std::size_t slot, const std::string &scriptPath,
			const std::string &scriptName, const std::string &interpreter,
			std::size_t now);
	void	handleCgiInput(std::size_t slot, std::size_t now);
	void	handleCgiOutput(std::size_t slot, std::size_t now);
	void	queueCgiHead(std::size_t slot);
	void	finishCgi(std::size_t slot, std::size_t now);
	void	unregisterCgi(std::size_t slot);
	void	cgiFailure(std::size_t slot, unsigned status, std::size_t now);
	void	expireClients(std::size_t now);

	std::size_t	freeClientSlot(void) const;
	int			findListener(int fd) const;
	int			nextTimeout(int limit, std::size_t now) const;

	const Config		&_config;
	PollSet				_poll;
	Listener			_listeners[SERVER_MAX_LISTENERS];
	const ServerConfig	*_owners[SERVER_MAX_LISTENERS];
	std::size_t			_listenerCount;
	Client				_clients[SERVER_MAX_CLIENTS];
	std::map<int, std::size_t>	_clientSlots;
	std::map<int, std::size_t>	_cgiInputs;
	std::map<int, std::size_t>	_cgiOutputs;
	std::size_t			_clientCount;
	int					_signalFd;
	bool				_stop;
	bool				_acceptPaused;
};

#endif
