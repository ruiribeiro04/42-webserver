#include "test_framework.hpp"
#include "Clock.hpp"

# include <cstddef>

TEST(clock, now_is_monotonic)
{
	const std::size_t	first = Clock::nowMs();
	const std::size_t	second = Clock::nowMs();

	CHECK(first > 0);
	CHECK(second >= first);
}

TEST(clock, repeated_reads_stay_in_milliseconds_range)
{
	const std::size_t	now = Clock::nowMs();

	// Less than a year of uptime in milliseconds is a sane lower bound for a
	// test process; the upper bound catches a mis-scaled conversion.
	CHECK(now > 0);
	CHECK(now < 1000UL * 60UL * 60UL * 24UL * 365UL * 100UL);
}
