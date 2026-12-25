#include "http/Pages.hpp"

#include "http/HttpError.hpp"
#include "http/Url.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <map>
#include <set>

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

std::string escapeHtml(const std::string &text)
{
	std::string result;

	for (std::size_t i = 0; i < text.size(); ++i)
	{
		switch (text[i])
		{
			case '&': result += "&amp;"; break;
			case '<': result += "&lt;"; break;
			case '>': result += "&gt;"; break;
			case '"': result += "&quot;"; break;
			case '\'': result += "&#39;"; break;
			default: result += text[i];
		}
	}
	return result;
}

static std::string makeLink(const std::string &target, const std::string &label)
{
	return "<a href=\"" + escapeHtml(target) + "\">" + escapeHtml(label) + "</a>";
}

static Response makePage(int status, const std::string &title, const std::string &content)
{
	Response response(status);

	response.addHeader("Content-Type", "text/html; charset=utf-8");
	response.body = "<!DOCTYPE html>\n<html>\n<head><title>" + title + "</title></head>\n";
	response.body += "<body>\n<h1>" + title + "</h1>\n" + content + "</body>\n</html>\n";
	return response;
}

static std::string findErrorPage(int status, const ServerConfig &server, const Location &location)
{
	if (location.errorPages.count(status) == 0)
		return "";
	return joinPath(server.defaults.root, location.errorPages.find(status)->second);
}

Response makeErrorResponse(int status, const ServerConfig &server, const Location &location)
{
	const std::string path = findErrorPage(status, server, location);
	struct stat info;

	if (path.empty() || stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) ||
		access(path.c_str(), R_OK) != 0)
	{
		const std::string number = toString(static_cast<unsigned long>(status));

		return makePage(status, number + " " + statusText(status), "");
	}

	Response response(status);

	response.setFile(path, static_cast<std::size_t>(info.st_size));
	return response;
}

Response makeRedirectResponse(int status, const std::string &target)
{
	const std::string content = "<p>" + makeLink(target, target) + "</p>\n";
	Response response = makePage(status, statusText(status), content);

	response.addHeader("Location", target);
	return response;
}

static std::set<std::string> readDirectory(const std::string &path)
{
	std::set<std::string> names;
	DIR *directory = opendir(path.c_str());

	if (directory == NULL)
		throw HttpError(403);

	const struct dirent *entry = readdir(directory);

	while (entry != NULL)
	{
		names.insert(entry->d_name);
		entry = readdir(directory);
	}
	closedir(directory);
	names.erase(".");
	names.erase("..");
	return names;
}

Response makeListingResponse(const std::string &urlPath, const std::string &directory)
{
	const std::set<std::string> names = readDirectory(directory);
	std::set<std::string>::const_iterator name;
	std::string list = "<ul>\n";

	for (name = names.begin(); name != names.end(); ++name)
		list += "<li>" + makeLink("./" + percentEncode(*name), *name) + "</li>\n";
	list += "</ul>\n";
	return makePage(200, "Index of " + escapeHtml(urlPath), list);
}
