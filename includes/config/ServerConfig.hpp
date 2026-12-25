#ifndef SERVERCONFIG_HPP
#define SERVERCONFIG_HPP

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Location
{
	std::string path;
	std::string root;
	std::vector<std::string> indexFiles;
	bool autoindex;
	std::set<std::string> methods;
	std::size_t maxBodySize;
	std::string uploadStore;
	int redirectStatus;
	std::string redirectTarget;
	std::map<int, std::string> errorPages;
	std::map<std::string, std::string> cgiInterpreters;

	Location();

	bool allowsMethod(const std::string &method) const;
	bool hasRedirect() const;
	bool contains(const std::string &urlPath) const;
	std::string filePathFor(const std::string &urlPath) const;
};

struct ListenAddress
{
	std::string host;
	int port;

	std::string toString() const;
};

struct ServerConfig
{
	std::vector<ListenAddress> listenAddresses;
	Location defaults;
	std::vector<Location> locations;

	const Location &findLocation(const std::string &urlPath) const;
};

#endif
