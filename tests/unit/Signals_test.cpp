#include "test_framework.hpp"
#include "Signals.hpp"

# include <poll.h>
# include <signal.h>

static bool	isReadable(int fd)
{
	struct pollfd	entry;

	entry.fd = fd;
	entry.events = POLLIN;
	entry.revents = 0;
	return (::poll(&entry, 1, 0) == 1);
}

TEST(signals, install_is_idempotent_and_provides_a_pipe)
{
	Signals::install();
	const int	first = Signals::readFd();

	Signals::install();
	CHECK(first >= 0);
	CHECK_EQ(first, Signals::readFd());
	Signals::reset();
	CHECK(!Signals::shutdownRequested());
}

TEST(signals, sigterm_requests_shutdown)
{
	Signals::install();
	Signals::reset();
	CHECK(!Signals::shutdownRequested());
	CHECK(::raise(SIGTERM) == 0);
	CHECK(Signals::shutdownRequested());
	Signals::reset();
	CHECK(!Signals::shutdownRequested());
}

TEST(signals, sigint_requests_shutdown)
{
	Signals::install();
	Signals::reset();
	CHECK(::raise(SIGINT) == 0);
	CHECK(Signals::shutdownRequested());
	Signals::reset();
	CHECK(!Signals::shutdownRequested());
}

TEST(signals, a_signal_wakes_up_a_blocked_poll)
{
	Signals::install();
	Signals::reset();
	CHECK(!isReadable(Signals::readFd()));
	CHECK(::raise(SIGTERM) == 0);
	CHECK(isReadable(Signals::readFd()));
	Signals::reset();
	CHECK(!isReadable(Signals::readFd()));
	CHECK(!Signals::shutdownRequested());
}

TEST(signals, sigpipe_is_ignored)
{
	Signals::install();
	Signals::reset();
	CHECK(::raise(SIGPIPE) == 0);
	CHECK(!Signals::shutdownRequested());
}
