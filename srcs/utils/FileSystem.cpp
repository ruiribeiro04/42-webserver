#include "utils/FileSystem.hpp"

#include "utils/Text.hpp"

#include <sys/stat.h>

bool fileExists(const std::string &path)
{
	struct stat info;

	return stat(path.c_str(), &info) == 0;
}

bool isDirectory(const std::string &path)
{
	struct stat info;

	return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool isRegularFile(const std::string &path)
{
	struct stat info;

	return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::string joinPath(const std::string &directory, const std::string &name)
{
	const bool directoryEnds = endsWith(directory, "/");
	const bool nameStarts = startsWith(name, "/");

	if (name.empty())
		return directory;
	if (directoryEnds && nameStarts)
		return directory + name.substr(1);
	if (directoryEnds || nameStarts)
		return directory + name;
	return directory + "/" + name;
}

std::string directoryOf(const std::string &path)
{
	const std::size_t slash = path.rfind('/');

	if (slash == std::string::npos)
		return ".";
	if (slash == 0)
		return "/";
	return path.substr(0, slash);
}

std::string fileNameOf(const std::string &path)
{
	return path.substr(path.rfind('/') + 1);
}

std::string extensionOf(const std::string &path)
{
	const std::string name = fileNameOf(path);
	const std::size_t dot = name.rfind('.');

	if (dot == std::string::npos || dot == 0)
		return "";
	return toLower(name.substr(dot));
}
