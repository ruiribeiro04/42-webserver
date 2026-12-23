#define _POSIX_C_SOURCE 200809L

#include "Signals.hpp"
#include "Error.hpp"
#include "Socket.hpp"

# include <cerrno>

# include <signal.h>
# include <unistd.h>

// The only global in the project. It lives here, next to the handler that sets
// it, so the unit-test binary (which does not link main.cpp) still defines it.
volatile sig_atomic_t	g_shutdown = 0;

static Socket					g_signalRead;
static Socket					g_signalWrite;
static bool						g_installed = false;

// Async-signal-safe: only sets a flag and writes one byte. If the pipe is
// full (two signals are already pending) the write fails and is ignored; the
// loop will notice the flag through poll() waking up on the next signal.
static void	handleShutdown(int number)
{
	(void)number;
	g_shutdown = 1;
	const int	fd = g_signalWrite.get();

	if (fd >= 0)
	{
		const char		byte = 'x';
		const ssize_t	written = ::write(fd, &byte, 1);

		(void)written;
	}
}

static void	installHandler(int number, void (*handler)(int))
{
	if (::signal(number, handler) == SIG_ERR)
	{
		throw SystemError("signal", errno);
	}
}

void	Signals::install(void)
{
	if (g_installed)
	{
		return;
	}

	int	fds[2];

	if (::pipe(fds) != 0)
	{
		throw SystemError("pipe", errno);
	}
	g_signalRead.reset(fds[0]);
	g_signalWrite.reset(fds[1]);
	g_signalRead.setNonBlocking();
	g_signalRead.setCloseOnExec();
	g_signalWrite.setNonBlocking();
	g_signalWrite.setCloseOnExec();
	installHandler(SIGINT, handleShutdown);
	installHandler(SIGTERM, handleShutdown);
	installHandler(SIGPIPE, SIG_IGN);
	g_installed = true;
}

int	Signals::readFd(void)
{
	return (g_signalRead.get());
}

bool	Signals::shutdownRequested(void)
{
	return (g_shutdown != 0);
}

void	Signals::reset(void)
{
	char	buffer[64];

	g_shutdown = 0;
	if (!g_signalRead.valid())
	{
		return;
	}
	while (::read(g_signalRead.get(), buffer, sizeof(buffer)) > 0)
	{
	}
}
