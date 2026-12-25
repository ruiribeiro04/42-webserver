#include "config/ConfigSettings.hpp"

#include "http/Request.hpp"
#include "utils/Text.hpp"

#include <limits>
#include <stdexcept>

typedef std::vector<std::string> Values;

static void requireCount(const Directive &directive, std::size_t count)
{
	if (directive.values.size() != count)
		throw std::runtime_error("'" + directive.name + "' needs " + toString(count) + " value(s)");
}

static void requireAny(const Directive &directive)
{
	if (directive.values.empty())
		throw std::runtime_error("'" + directive.name + "' needs at least one value");
}

static bool parseSwitch(const Directive &directive)
{
	requireCount(directive, 1);
	if (directive.values[0] != "on" && directive.values[0] != "off")
		throw std::runtime_error("'" + directive.name + "' must be on or off");
	return directive.values[0] == "on";
}

static std::size_t unitOf(char suffix)
{
	switch (suffix)
	{
		case 'k': return 1024;
		case 'm': return 1024 * 1024;
		case 'g': return 1024 * 1024 * 1024;
		default: return 1;
	}
}

static std::size_t parseSize(const Directive &directive)
{
	requireCount(directive, 1);

	std::string digits = toLower(directive.values[0]);
	const std::size_t unit = unitOf(digits[digits.size() - 1]);
	unsigned long number = 0;

	if (unit != 1)
		digits.erase(digits.size() - 1);
	if (!parseNumber(digits, 10, number) || number > std::numeric_limits<std::size_t>::max() / unit)
		throw std::runtime_error("invalid size '" + directive.values[0] + "'");
	return number * unit;
}

static std::set<std::string> parseMethods(const Directive &directive)
{
	std::set<std::string> methods;

	requireAny(directive);
	for (std::size_t i = 0; i < directive.values.size(); ++i)
	{
		if (!isImplementedMethod(directive.values[i]))
			throw std::runtime_error("unknown method '" + directive.values[i] + "'");
		methods.insert(directive.values[i]);
	}
	return methods;
}

static void addErrorPage(const Directive &directive, Location &location)
{
	unsigned long status = 0;

	requireCount(directive, 2);
	if (!parseNumber(directive.values[0], 10, status) || status < 400 || status > 599)
		throw std::runtime_error("'error_page' needs a status from 400 to 599");
	location.errorPages[static_cast<int>(status)] = directive.values[1];
}

static void addCgi(const Directive &directive, Location &location)
{
	requireCount(directive, 2);

	const std::string extension = toLower(directive.values[0]);
	const std::string &interpreter = directive.values[1];

	if (!startsWith(extension, "."))
		throw std::runtime_error("a CGI extension must look like '.py'");
	if (!startsWith(interpreter, "/"))
		throw std::runtime_error("a CGI interpreter must be an absolute path");
	location.cgiInterpreters[extension] = interpreter;
}

static std::string singleValue(const Directive &directive)
{
	requireCount(directive, 1);
	return directive.values[0];
}

static Values nonEmptyValues(const Directive &directive)
{
	requireAny(directive);
	return directive.values;
}

void applySetting(const Directive &directive, Location &location)
{
	const std::string &name = directive.name;

	if (name == "root")
		location.root = singleValue(directive);
	else if (name == "upload_store")
		location.uploadStore = singleValue(directive);
	else if (name == "index")
		location.indexFiles = nonEmptyValues(directive);
	else if (name == "autoindex")
		location.autoindex = parseSwitch(directive);
	else if (name == "allow_methods")
		location.methods = parseMethods(directive);
	else if (name == "client_max_body_size")
		location.maxBodySize = parseSize(directive);
	else if (name == "error_page")
		addErrorPage(directive, location);
	else if (name == "cgi_path")
		addCgi(directive, location);
	else
		throw std::runtime_error("unknown or misplaced directive '" + name + "'");
}

void applyRedirect(const Directive &directive, Location &location)
{
	unsigned long status = 0;

	requireCount(directive, 2);
	if (!parseNumber(directive.values[0], 10, status) ||
		(status != 301 && status != 302 && status != 303 && status != 307 && status != 308))
		throw std::runtime_error("'return' needs 301, 302, 303, 307 or 308");
	location.redirectStatus = static_cast<int>(status);
	location.redirectTarget = directive.values[1];
}

ListenAddress parseListen(const Directive &directive)
{
	requireCount(directive, 1);

	const std::string &value = directive.values[0];
	const std::size_t colon = value.find(':');
	const bool hasHost = (colon != std::string::npos);
	const std::string port = hasHost ? value.substr(colon + 1) : value;
	unsigned long number = 0;
	ListenAddress address;

	address.host = hasHost ? value.substr(0, colon) : "0.0.0.0";
	if (address.host.empty() || !parseNumber(port, 10, number) || number == 0 || number > 65535)
		throw std::runtime_error("invalid listen address '" + value + "'");
	address.port = static_cast<int>(number);
	return address;
}
