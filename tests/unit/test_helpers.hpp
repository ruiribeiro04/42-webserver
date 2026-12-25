#ifndef TEST_HELPERS_HPP
#define TEST_HELPERS_HPP

#include "http/HttpError.hpp"
#include "test_framework.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include <sys/stat.h>
#include <unistd.h>

#define CHECK_STATUS(expression, expected)                                                         \
	do                                                                                             \
	{                                                                                              \
		int thrown = 0;                                                                            \
		try                                                                                        \
		{                                                                                          \
			(void)(expression);                                                                    \
		}                                                                                          \
		catch (const HttpError &error)                                                             \
		{                                                                                          \
			thrown = error.status();                                                               \
		}                                                                                          \
		CHECK_EQ(thrown, expected);                                                                \
	} while (false)

class TempDir
{
public:
	TempDir()
	{
		char name[] = "/tmp/webserv-unit-XXXXXX";

		path = mkdtemp(name);
	}

	~TempDir()
	{
		const std::string command = "rm -rf " + path;

		if (std::system(command.c_str()) != 0)
			return;
	}

	std::string addFile(const std::string &name, const std::string &content)
	{
		std::ofstream file((path + "/" + name).c_str());

		file << content;
		return path + "/" + name;
	}

	std::string addDirectory(const std::string &name)
	{
		mkdir((path + "/" + name).c_str(), 0755);
		return path + "/" + name;
	}

	void addLink(const std::string &name, const std::string &target)
	{
		if (symlink(target.c_str(), (path + "/" + name).c_str()) != 0)
			failTest(__FILE__, __LINE__, "cannot create a link");
	}

	std::string read(const std::string &name) const
	{
		std::ifstream file((path + "/" + name).c_str());
		std::ostringstream content;

		content << file.rdbuf();
		return content.str();
	}

	std::string path;
};

#endif
