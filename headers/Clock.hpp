#ifndef WEBSERV_CLOCK_HPP
# define WEBSERV_CLOCK_HPP

# include <cstddef>

// Monotonic millisecond clock. Every deadline in the server is expressed in
// these milliseconds, and the state machines take "now" as a parameter, so
// tests can simulate time instead of sleeping.
class Clock
{
public:
	// Throws SystemError when the platform clock is unavailable.
	static std::size_t	nowMs(void);

private:
	Clock(void);
	Clock(const Clock &other);
	Clock &operator=(const Clock &other);
};

#endif
