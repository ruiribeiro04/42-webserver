#ifndef WEBSERV_LOGGER_HPP
# define WEBSERV_LOGGER_HPP

# include <string>

// Process-wide, level-filtered logger. It is the only place in the project
// (besides main.cpp) allowed to write to stderr, and it never throws: a
// logging failure must not take the server down.
class Logger
{
public:
	enum Level
	{
		DEBUG = 0,
		INFO,
		WARN,
		ERROR,
		OFF
	};

	static void	setLevel(Level level);
	static Level	level(void);

	static void	debug(const std::string &message);
	static void	info(const std::string &message);
	static void	warn(const std::string &message);
	static void	error(const std::string &message);

	static void	log(Level level, const std::string &message);

private:
	Logger(void);
	Logger(const Logger &other);
	Logger &operator=(const Logger &other);

	static Level		_level;
	static const char	*nameOf(Level level);
};

#endif
