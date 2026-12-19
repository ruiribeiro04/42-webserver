#ifndef WEBSERV_TEST_RANDOM_HPP
# define WEBSERV_TEST_RANDOM_HPP

# include <cstddef>

// Deterministic pseudo-random generator for property-style tests.
// Fixed 32-bit LCG: identical sequences on every platform, no <random>.
namespace testfw
{

class Random
{
public:
	explicit Random(unsigned long seed)
		: _state(seed == 0 ? 0x9E3779B9UL : seed) {}

	unsigned long next()
	{
		_state = (_state * 1103515245UL + 12345UL) & 0xFFFFFFFFUL;
		return _state >> 16;
	}

	std::size_t below(std::size_t bound)
	{
		if (bound == 0)
			return 0;
		return static_cast<std::size_t>(next() % static_cast<unsigned long>(bound));
	}

private:
	unsigned long	_state;
};

} // namespace testfw

#endif
