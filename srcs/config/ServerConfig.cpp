#include "config/ServerConfig.hpp"

#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

Location::Location()
	: path("/"),
	  root("www"),
	  indexFiles(1, "index.html"),
	  autoindex(false),
	  maxBodySize(1024 * 1024),
	  redirectStatus(0)
{
	methods.insert("GET");
	methods.insert("HEAD");
	methods.insert("POST");
	methods.insert("DELETE");
}

bool Location::allowsMethod(const std::string &method) const
{
	return methods.count(method) == 1;
}

bool Location::hasRedirect() const
{
	return redirectStatus != 0;
}

bool Location::contains(const std::string &urlPath) const
{
	return path == "/" || urlPath == path || startsWith(urlPath, path + "/");
}

std::string Location::filePathFor(const std::string &urlPath) const
{
	return joinPath(root, urlPath.substr(path.size()));
}

std::string ListenAddress::toString() const
{
	return host + ":" + ::toString(static_cast<unsigned long>(port));
}

const Location &ServerConfig::findLocation(const std::string &urlPath) const
{
	const Location *best = &defaults;

	for (std::size_t i = 0; i < locations.size(); ++i)
	{
		const bool isLonger = locations[i].path.size() >= best->path.size();

		if (isLonger && locations[i].contains(urlPath))
			best = &locations[i];
	}
	return *best;
}
