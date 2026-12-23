#include "webserv.hpp"

# include <exception>
# include <iostream>

static const char *const	DEFAULT_CONFIG_PATH = "configs/default.conf";

int	main(int argc, char **argv)
{
	const char	*path = DEFAULT_CONFIG_PATH;

	if (argc > 2)
	{
		std::cerr << "usage: " << argv[0] << " [configuration file]\n";
		return (2);
	}
	if (argc == 2)
	{
		path = argv[1];
	}
	try
	{
		const Config	config = Config::loadFromFile(path);

		Logger::setLevel(Logger::INFO);
		Server	server(config);

		server.open();
		server.run();
	}
	catch (const std::exception &error)
	{
		std::cerr << "webserv: " << error.what() << "\n";
		return (1);
	}
	catch (...)
	{
		std::cerr << "webserv: unknown fatal error\n";
		return (1);
	}
	return (0);
}
