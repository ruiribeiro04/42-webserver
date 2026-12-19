#include "http/Mime.hpp"
#include "util/Str.hpp"

# include <map>

namespace webserv
{
namespace http
{

namespace
{

std::map<std::string, std::string> buildTable()
{
	std::map<std::string, std::string>	table;

	table["html"] = "text/html";
	table["htm"] = "text/html";
	table["css"] = "text/css";
	table["js"] = "text/javascript";
	table["json"] = "application/json";
	table["txt"] = "text/plain";
	table["md"] = "text/markdown";
	table["xml"] = "application/xml";
	table["svg"] = "image/svg+xml";
	table["png"] = "image/png";
	table["jpg"] = "image/jpeg";
	table["jpeg"] = "image/jpeg";
	table["gif"] = "image/gif";
	table["webp"] = "image/webp";
	table["ico"] = "image/x-icon";
	table["pdf"] = "application/pdf";
	table["zip"] = "application/zip";
	table["gz"] = "application/gzip";
	table["tar"] = "application/x-tar";
	table["mp4"] = "video/mp4";
	table["webm"] = "video/webm";
	table["mp3"] = "audio/mpeg";
	table["wav"] = "audio/wav";
	table["ogg"] = "audio/ogg";
	table["woff"] = "font/woff";
	table["woff2"] = "font/woff2";
	table["ttf"] = "font/ttf";
	table["otf"] = "font/otf";
	table["wasm"] = "application/wasm";
	table["php"] = "application/x-httpd-php";
	return table;
}

const std::string &fallbackType()
{
	static const std::string	type("application/octet-stream");

	return type;
}

} // namespace

const std::string &Mime::forPath(const std::string &path)
{
	static const std::map<std::string, std::string>	table = buildTable();
	const std::size_t	slash = path.find_last_of('/');
	const std::size_t	dot = path.find_last_of('.');

	if (dot == std::string::npos)
		return fallbackType();
	if (slash != std::string::npos && dot < slash)
		return fallbackType();
	// Dotfiles (".hidden") and trailing dots ("file.") have no extension.
	if (dot == 0 || (slash != std::string::npos && dot == slash + 1))
		return fallbackType();
	if (dot + 1 >= path.size())
		return fallbackType();

	const std::string	extension = util::str::toLowerAscii(path.substr(dot + 1));
	std::map<std::string, std::string>::const_iterator	found = table.find(extension);

	if (found == table.end())
		return fallbackType();
	return found->second;
}

} // namespace http
} // namespace webserv
