#include "test_framework.hpp"
#include "Config.hpp"
#include "ConfigError.hpp"
#include "Error.hpp"
#include "Location.hpp"

#include <cstddef>
#include <string>

TEST(config_files, default_configuration_loads)
{
	const Config		config = Config::loadFromFile("configs/default.conf");
	const ServerConfig	&server = config.serverAt(0);
	const Location		&cgi = server.matchLocation("/cgi-bin/run.py");
	std::string			path;
	std::string			interpreter;

	CHECK_EQ(static_cast<std::size_t>(1), config.size());
	CHECK_EQ(static_cast<std::size_t>(1), server.listens().size());
	CHECK_EQ(8080, server.listens()[0].port());
	CHECK_EQ(std::string("www"), server.root());
	CHECK_EQ(static_cast<std::size_t>(6), server.locations().size());

	CHECK_EQ(std::string("/upload"),
		server.matchLocation("/upload/file.txt").prefix());
	CHECK(server.matchLocation("/upload/file.txt").hasUploadStore());
	CHECK_EQ(static_cast<unsigned long>(10UL * 1024UL * 1024UL),
		server.matchLocation("/upload/file.txt").clientMaxBodySize());

	CHECK(server.matchLocation("/files/").autoindex());
	CHECK_EQ(std::string("/files"),
		server.matchLocation("/files/").prefix());

	CHECK(server.matchLocation("/old").hasRedirect());
	CHECK_EQ(301, server.matchLocation("/old").redirectCode());
	CHECK_EQ(std::string("/new.html"),
		server.matchLocation("/old").redirectTarget());

	CHECK(server.errorPage(404, path));
	CHECK_EQ(std::string("/errors/404.html"), path);

	CHECK_EQ(std::string("/cgi-bin"), cgi.prefix());
	CHECK(cgi.cgiInterpreterForPath("/cgi-bin/run.py", interpreter));
	CHECK_EQ(std::string("/usr/bin/python3"), interpreter);
}

TEST(config_files, eval_multi_configuration_loads)
{
	const Config	config = Config::loadFromFile("configs/eval/multi.conf");

	CHECK_EQ(static_cast<std::size_t>(2), config.size());
	CHECK_EQ(8080, config.serverAt(0).listens()[0].port());
	CHECK_EQ(8081, config.serverAt(1).listens()[0].port());
	CHECK_EQ(std::string("www/site1"), config.serverAt(0).root());
	CHECK_EQ(std::string("www/site2"), config.serverAt(1).root());
	CHECK(config.serverAt(0).hasServerName("site-one.local"));
	CHECK(config.serverAt(1).hasServerName("site-two.local"));
	CHECK(config.serverAt(1).matchLocation("/files").autoindex());
}

TEST(config_files, invalid_fixtures_are_rejected)
{
	const char *const	files[] = {
		"configs/invalid/missing-semicolon.conf",
		"configs/invalid/duplicate-listen.conf",
		"configs/invalid/unknown-directive.conf",
		"configs/invalid/bad-port.conf",
		"configs/invalid/parent-root.conf",
		"configs/invalid/cgi-without-interpreter.conf",
		"configs/invalid/unterminated.conf",
		"configs/invalid/duplicate-location.conf"
	};
	const std::size_t	count = sizeof(files) / sizeof(files[0]);

	for (std::size_t index = 0; index < count; ++index)
	{
		CHECK_THROWS(Config::loadFromFile(files[index]), ConfigError);
	}
}

TEST(config_files, missing_file_raises_a_plain_error)
{
	CHECK_THROWS(Config::loadFromFile("configs/does-not-exist.conf"),
		Error);
}

TEST(config_files, errors_carry_the_file_and_position)
{
	try
	{
		Config::loadFromString("server {\n\tlisten nope;\n}\n",
			"named.conf");
	}
	catch (const ConfigError &error)
	{
		CHECK_EQ(std::string("named.conf"), error.file());
		CHECK_EQ(static_cast<std::size_t>(2), error.line());
		CHECK_EQ(static_cast<std::size_t>(9), error.column());
		CHECK(std::string(error.what()).find("named.conf:2:9:")
			!= std::string::npos);
		return;
	}
	CHECK(false);
}
