#define _POSIX_C_SOURCE 200809L

#include "Clock.hpp"
#include "Error.hpp"

# include <cerrno>
# include <ctime>

std::size_t	Clock::nowMs(void)
{
	struct timespec	now;

	if (::clock_gettime(CLOCK_MONOTONIC, &now) != 0)
	{
		throw SystemError("clock_gettime", errno);
	}
	return (static_cast<std::size_t>(now.tv_sec) * 1000UL
		+ static_cast<std::size_t>(now.tv_nsec) / 1000000UL);
}
