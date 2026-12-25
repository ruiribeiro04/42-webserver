#include "config/ConfigParser.hpp"
#include "network/Server.hpp"

#include <exception>
#include <iostream>
#include <vector>

int main(int argc, char **argv)
{
	const char *configFile = "configs/default.conf";

	if (argc > 2)
	{
		std::cerr << "usage: " << argv[0] << " [configuration file]" << std::endl;
		return 2;
	}
	if (argc == 2)
		configFile = argv[1];
	try
	{
		const std::vector<ServerConfig> configs = loadConfigFile(configFile);
		Server server(configs);

		server.openListeningSockets();
		server.run();
	}
	catch (const std::exception &error)
	{
		std::cerr << "webserv: " << error.what() << std::endl;
		return 1;
	}
	return 0;
}
