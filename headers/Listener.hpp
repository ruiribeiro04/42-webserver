#ifndef WEBSERV_LISTENER_HPP
# define WEBSERV_LISTENER_HPP

# include <cstddef>
# include <string>

# include "Listen.hpp"
# include "Socket.hpp"

// A bound, listening, non-blocking socket for one configured address.
//
// open() resolves the host with getaddrinfo and tries every result until one
// binds. SO_REUSEADDR lets a restart succeed while the old sockets sit in
// TIME_WAIT; a second live server on the same host:port still fails with
// EADDRINUSE, which is what makes "start it twice" exit cleanly.
class Listener
{
public:
	Listener(void);
	explicit Listener(const Listen &address);
	~Listener(void);

	// Throws Error when the address cannot be resolved or bound.
	void	open(const Listen &address);
	void	close(void);

	bool	valid(void) const;
	int		fd(void) const;

	const Listen	&address(void) const;

	// Actually bound port. It differs from address().port() only for an
	// ephemeral bind (port 0), which the tests use.
	int		port(void) const;

	// Non-blocking accept. On success `result` owns the new socket and the
	// peer is reported as numeric host and port. When no connection is
	// pending, `result` is left invalid and nothing is thrown; other failures
	// throw SystemError (fd exhaustion in particular).
	void	accept(Socket &result, std::string &peerHost, int &peerPort);

private:
	Listener(const Listener &other);
	Listener &operator=(const Listener &other);

	int		resolvePort(void) const;

	Socket	_socket;
	Listen	_address;
	int		_port;
};

#endif
