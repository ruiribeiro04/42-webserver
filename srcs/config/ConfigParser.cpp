#include "config/ConfigParser.hpp"

#include "config/ConfigSettings.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

static void forbidRepetition(const Directive &directive, std::set<std::string> &seen)
{
	const bool repeatable = directive.name == "listen" || directive.name == "error_page" ||
		directive.name == "cgi_path";

	if (!repeatable && !seen.insert(directive.name).second)
		throw std::runtime_error("duplicate '" + directive.name + "'");
}

ConfigParser::ConfigParser(const std::string &text, const std::string &fileName)
	: _fileName(fileName), _tokens(text)
{
}

std::vector<ServerConfig> ConfigParser::parse()
{
	try
	{
		return parseServers();
	}
	catch (const std::runtime_error &error)
	{
		std::ostringstream message;

		message << _fileName << ":" << _tokens.currentLine() << ": " << error.what();
		throw std::runtime_error(message.str());
	}
}

std::vector<ServerConfig> ConfigParser::parseServers()
{
	std::vector<ServerConfig> servers;

	while (!_tokens.atEnd())
		servers.push_back(parseServer());
	if (servers.empty())
		throw std::runtime_error("no server block");
	return servers;
}

ServerConfig ConfigParser::parseServer()
{
	ServerConfig server;
	std::set<std::string> seen;
	std::vector<std::size_t> locationStarts;

	_tokens.expect("server");
	_tokens.expect("{");
	while (!_tokens.nextIs("}"))
	{
		if (_tokens.nextIs("location"))
		{
			locationStarts.push_back(_tokens.position());
			_tokens.skipBlock();
			continue;
		}

		const Directive directive = _tokens.takeDirective();

		forbidRepetition(directive, seen);
		if (directive.name == "listen")
			addListenAddress(directive, server);
		else
			applySetting(directive, server.defaults);
	}
	if (server.listenAddresses.empty())
		throw std::runtime_error("server block without 'listen'");

	parseLocations(locationStarts, server);
	_tokens.expect("}");
	return server;
}

void ConfigParser::parseLocations(const std::vector<std::size_t> &starts, ServerConfig &server)
{
	const std::size_t serverEnd = _tokens.position();

	for (std::size_t i = 0; i < starts.size(); ++i)
	{
		_tokens.goTo(starts[i]);
		server.locations.push_back(parseLocation(server));
	}
	_tokens.goTo(serverEnd);
}

Location ConfigParser::parseLocation(const ServerConfig &server)
{
	Location location = server.defaults;
	std::set<std::string> seen;

	_tokens.expect("location");
	location.path = parseLocationPath(server);
	location.root = joinPath(server.defaults.root, location.path);
	_tokens.expect("{");
	while (!_tokens.nextIs("}"))
	{
		const Directive directive = _tokens.takeDirective();

		forbidRepetition(directive, seen);
		if (directive.name == "return")
			applyRedirect(directive, location);
		else
			applySetting(directive, location);
	}
	_tokens.expect("}");
	return location;
}

std::string ConfigParser::parseLocationPath(const ServerConfig &server)
{
	std::string path = _tokens.takeWord();

	if (!startsWith(path, "/"))
		throw std::runtime_error("a location path must start with '/'");
	if (path.size() > 1 && endsWith(path, "/"))
		path.erase(path.size() - 1);
	for (std::size_t i = 0; i < server.locations.size(); ++i)
		if (server.locations[i].path == path)
			throw std::runtime_error("duplicate location '" + path + "'");
	return path;
}

void ConfigParser::addListenAddress(const Directive &directive, ServerConfig &server)
{
	const ListenAddress address = parseListen(directive);
	const std::string name = address.toString();

	if (!_usedAddresses.insert(name).second)
		throw std::runtime_error("duplicate listen " + name);
	server.listenAddresses.push_back(address);
}

std::vector<ServerConfig> loadConfigFile(const std::string &fileName)
{
	std::ifstream file(fileName.c_str());
	std::ostringstream text;

	if (!file || isDirectory(fileName))
		throw std::runtime_error("cannot open configuration file " + fileName);
	text << file.rdbuf();
	return ConfigParser(text.str(), fileName).parse();
}
