#include "Logger.hpp"

# include <iostream>

Logger::Level	Logger::_level = Logger::WARN;

void	Logger::setLevel(Level level)
{
	_level = level;
}

Logger::Level	Logger::level(void)
{
	return (_level);
}

void	Logger::debug(const std::string &message)
{
	log(DEBUG, message);
}

void	Logger::info(const std::string &message)
{
	log(INFO, message);
}

void	Logger::warn(const std::string &message)
{
	log(WARN, message);
}

void	Logger::error(const std::string &message)
{
	log(ERROR, message);
}

void	Logger::log(Level level, const std::string &message)
{
	if (_level == OFF || level == OFF || level < _level)
	{
		return;
	}
	std::cerr << "[webserv] " << nameOf(level) << ": " << message << "\n";
}

const char	*Logger::nameOf(Level level)
{
	switch (level)
	{
	case DEBUG:
		return ("DEBUG");
	case INFO:
		return ("INFO");
	case WARN:
		return ("WARN");
	case ERROR:
		return ("ERROR");
	case OFF:
		return ("OFF");
	}
	return ("?");
}
