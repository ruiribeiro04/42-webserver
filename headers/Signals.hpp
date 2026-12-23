#ifndef WEBSERV_SIGNALS_HPP
# define WEBSERV_SIGNALS_HPP

// Process signal setup.
//
// install() ignores SIGPIPE (a closed peer must not kill the server) and
// routes SIGINT/SIGTERM through an async-signal-safe self-pipe: the handler
// sets g_shutdown and writes one byte, so a poll() blocked in the event loop
// wakes up immediately instead of waiting for its timeout.
class Signals
{
public:
	// Idempotent. Throws SystemError when the pipe or signal() fails.
	static void	install(void);

	// Read end of the self-pipe, or -1 before install().
	static int	readFd(void);

	// True once SIGINT or SIGTERM has been delivered.
	static bool	shutdownRequested(void);

	// Clears the flag and drains the self-pipe. Tests use it between cases;
	// the server never needs it.
	static void	reset(void);

private:
	Signals(void);
	Signals(const Signals &other);
	Signals &operator=(const Signals &other);
};

#endif
