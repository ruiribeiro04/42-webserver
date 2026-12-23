#include "StaticHandler.hpp"

#include "Directory.hpp"
#include "Html.hpp"
#include "HttpDate.hpp"
#include "HttpMethod.hpp"
#include "HttpStatus.hpp"
#include "Mime.hpp"
#include "PathResolver.hpp"
#include "PercentCodec.hpp"
#include "Str.hpp"
#include "UploadHandler.hpp"
#include "Uri.hpp"
#include "UriError.hpp"

# include <algorithm>
# include <cstddef>
# include <string>
# include <vector>

# include <unistd.h>

static const std::size_t	ERROR_PAGE_LIMIT = 1024UL * 1024UL;
static const std::size_t	READ_CHUNK = 65536;

static std::string	htmlPage(const std::string &title,
	const std::string &extra)
{
	const std::string	escaped = Html::escape(title);
	std::string			page("<!DOCTYPE html>\n<html>\n<head>\n");

	page += "<meta charset=\"utf-8\">\n<title>";
	page += escaped;
	page += "</title>\n</head>\n<body>\n<h1>";
	page += escaped;
	page += "</h1>\n";
	page += extra;
	page += "</body>\n</html>\n";
	return (page);
}

// If-None-Match is a comma-separated list; weak validators ("W/") compare
// like their strong form for our purposes because the ETag is content-based
// (size + mtime).
static bool	etagMatches(const std::string &condition,
	const std::string &etag)
{
	const std::vector<std::string>	tokens = Str::split(condition, ',');

	for (std::size_t index = 0; index < tokens.size(); ++index)
	{
		std::string	value = Str::trim(tokens[index]);

		if (value.size() > 2 && value[0] == 'W' && value[1] == '/')
		{
			value = Str::trim(value.substr(2));
		}
		if (value == etag)
		{
			return (true);
		}
	}
	return (false);
}

// Extension mapping first; then an executable dropped into a CGI location
// (this is how the provided `cgi_tester` is exercised without renaming it).
static bool	resolveInterpreter(const Location &location,
	const std::string &path, std::string &interpreter)
{
	if (location.cgiInterpreterForPath(path, interpreter))
	{
		return (true);
	}
	if (location.cgiExtensions().empty()
		|| ::access(path.c_str(), X_OK) != 0)
	{
		return (false);
	}
	interpreter = Str::baseName(path);
	return (true);
}

StaticHandler::StaticHandler(void)
{
}

StaticHandler::StaticHandler(const StaticHandler &other)
{
	(void)other;
}

StaticHandler &StaticHandler::operator=(const StaticHandler &other)
{
	(void)other;
	return (*this);
}

StaticHandler::~StaticHandler(void)
{
}

StaticHandler::Outcome	StaticHandler::handle(const Request &request,
	const ServerConfig &server, const Location &location, Response &response,
	File &file, CgiTarget *cgi) const
{
	if (location.hasRedirect())
	{
		return (redirect(location, response));
	}
	if (!location.allowsMethod(request.methodMask()))
	{
		return (methodNotAllowed(request, location, response));
	}
	if (cgi != NULL && (request.methodMask() == HttpMethod::GET
			|| request.methodMask() == HttpMethod::HEAD
			|| request.methodMask() == HttpMethod::POST))
	{
		std::string	path;

		if (PathResolver::join(location.root(), request.uri().segments(),
				path)
			&& File::isContained(location.root(), path))
		{
			std::string	interpreter;

			if (resolveInterpreter(location, path, interpreter))
			{
				File	probe;

				if (probe.openRead(path) == File::OPENED)
				{
					probe.close();
					cgi->scriptPath = path;
					cgi->scriptName = request.uri().path();
					cgi->interpreter = interpreter;
					return (CGI);
				}
			}
		}
	}
	if (request.methodMask() != HttpMethod::GET
		&& request.methodMask() != HttpMethod::HEAD)
	{
		if (request.methodMask() == HttpMethod::POST)
		{
			return (post(request, server, location, response));
		}
		if (request.methodMask() == HttpMethod::DELETE)
		{
			return (remove(request, server, location, response));
		}
		error(server, location, HttpStatus::HTTP_NOT_IMPLEMENTED, response);
		return (COMPLETE);
	}
	return (serve(request, server, location, response, file));
}

static unsigned	statusFor(UploadHandler::Outcome outcome)
{
	switch (outcome)
	{
	case UploadHandler::BAD_REQUEST:
		return (HttpStatus::HTTP_BAD_REQUEST);
	case UploadHandler::FORBIDDEN:
		return (HttpStatus::HTTP_FORBIDDEN);
	case UploadHandler::NOT_FOUND:
		return (HttpStatus::HTTP_NOT_FOUND);
	case UploadHandler::CONFLICT:
		return (HttpStatus::HTTP_CONFLICT);
	case UploadHandler::FAILED:
		return (HttpStatus::HTTP_INTERNAL_SERVER_ERROR);
	case UploadHandler::OK:
		break;
	}
	return (HttpStatus::HTTP_INTERNAL_SERVER_ERROR);
}

StaticHandler::Outcome	StaticHandler::post(const Request &request,
	const ServerConfig &server, const Location &location,
	Response &response) const
{
	UploadHandler				handler;
	std::vector<std::string>	saved;
	const UploadHandler::Outcome	outcome = handler.store(request, location,
			saved);

	if (outcome != UploadHandler::OK)
	{
		error(server, location, statusFor(outcome), response);
		return (COMPLETE);
	}

	std::string	body("stored:\n");

	for (std::size_t index = 0; index < saved.size(); ++index)
	{
		body += "- ";
		body += saved[index];
		body += "\n";
	}
	response.setStatus(HttpStatus::HTTP_CREATED);
	response.setHeader("Content-Type", "text/plain");
	response.setBody(body);
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::remove(const Request &request,
	const ServerConfig &server, const Location &location,
	Response &response) const
{
	UploadHandler				handler;
	const UploadHandler::Outcome	outcome = handler.remove(request, location);

	if (outcome != UploadHandler::OK)
	{
		error(server, location, statusFor(outcome), response);
		return (COMPLETE);
	}
	response.setStatus(HttpStatus::HTTP_NO_CONTENT);
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::redirect(const Location &location,
	Response &response) const
{
	const std::string	&target = location.redirectTarget();
	const unsigned		code = static_cast<unsigned>(location.redirectCode());

	response.setStatus(code);
	response.setHeader("Location", target);
	response.setHeader("Content-Type", "text/html; charset=utf-8");
	response.setBody(htmlPage(std::string(HttpStatus::reason(code)),
			"<p><a href=\"" + Html::escape(target) + "\">"
			+ Html::escape(target) + "</a></p>\n"));
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::methodNotAllowed(
	const Request &request, const Location &location, Response &response) const
{
	response.setStatus(HttpStatus::HTTP_METHOD_NOT_ALLOWED);
	response.setHeader("Allow", HttpMethod::join(location.methods()));
	response.setHeader("Content-Type", "text/html; charset=utf-8");
	response.setBody(htmlPage("405 Method Not Allowed",
			"<p>This resource does not accept "
			+ Html::escape(request.method()) + ".</p>\n"));
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::serve(const Request &request,
	const ServerConfig &server, const Location &location, Response &response,
	File &file) const
{
	std::string	path;

	if (!PathResolver::join(location.root(), request.uri().segments(), path))
	{
		error(server, location, HttpStatus::HTTP_NOT_FOUND, response);
		return (COMPLETE);
	}
	return (servePath(request, server, location, path, response, file));
}

StaticHandler::Outcome	StaticHandler::servePath(const Request &request,
	const ServerConfig &server, const Location &location,
	const std::string &path, Response &response, File &file) const
{
	if (!File::isContained(location.root(), path))
	{
		error(server, location, HttpStatus::HTTP_FORBIDDEN, response);
		return (COMPLETE);
	}
	const File::OpenResult	result = file.openRead(path);

	if (result == File::DIRECTORY)
	{
		return (serveDirectory(request, server, location, path, response,
				file));
	}
	if (result == File::OPENED)
	{
		const Outcome	outcome = deliver(request, response, file, path);

		if (outcome == COMPLETE)
		{
			file.close();
		}
		return (outcome);
	}
	if (result == File::MISSING)
	{
		error(server, location, HttpStatus::HTTP_NOT_FOUND, response);
		return (COMPLETE);
	}
	error(server, location, result == File::FAILED
		? HttpStatus::HTTP_INTERNAL_SERVER_ERROR
		: HttpStatus::HTTP_FORBIDDEN, response);
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::serveDirectory(const Request &request,
	const ServerConfig &server, const Location &location,
	const std::string &path, Response &response, File &file) const
{
	if (!request.uri().endsWithSlash())
	{
		std::string	target = PercentCodec::encodePath(request.uri().path());

		target += "/";
		if (request.uri().hasQuery())
		{
			target += "?";
			target += request.uri().query();
		}
		response.setStatus(HttpStatus::HTTP_MOVED_PERMANENTLY);
		response.setHeader("Location", target);
		response.setHeader("Content-Type", "text/html; charset=utf-8");
		response.setBody(htmlPage("301 Moved Permanently",
				"<p><a href=\"" + Html::escape(target) + "\">"
				+ Html::escape(target) + "</a></p>\n"));
		return (COMPLETE);
	}

	const std::vector<std::string>	&indexes = location.indexes();

	for (std::size_t index = 0; index < indexes.size(); ++index)
	{
		File		candidate;
		std::string	indexPath;

		if (!PathResolver::isSafeSegment(indexes[index]))
		{
			continue;
		}
		indexPath = path;
		if (!indexPath.empty() && indexPath[indexPath.size() - 1] != '/')
		{
			indexPath += "/";
		}
		indexPath += indexes[index];
		if (!File::isContained(location.root(), indexPath)
			|| candidate.openRead(indexPath) != File::OPENED)
		{
			continue;
		}
		file.swap(candidate);
		const Outcome	outcome = deliver(request, response, file, indexPath);

		if (outcome == COMPLETE)
		{
			file.close();
		}
		return (outcome);
	}
	if (location.autoindex())
	{
		return (listDirectory(request, path, response));
	}
	error(server, location, HttpStatus::HTTP_FORBIDDEN, response);
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::listDirectory(const Request &request,
	const std::string &path, Response &response) const
{
	Directory					directory;
	std::vector<std::string>	names;
	std::string					name;

	if (!directory.open(path))
	{
		response.setStatus(HttpStatus::HTTP_FORBIDDEN);
		response.setHeader("Content-Type", "text/html; charset=utf-8");
		response.setBody(htmlPage("403 Forbidden", ""));
		return (COMPLETE);
	}
	while (directory.next(name))
	{
		names.push_back(name);
	}
	std::sort(names.begin(), names.end());

	std::string	list("<ul>\n");

	for (std::size_t index = 0; index < names.size(); ++index)
	{
		const std::string	href = PercentCodec::encode(names[index]);
		const std::string	label = Html::escape(names[index]);

		list += "<li><a href=\"";
		list += href;
		list += "\">";
		list += label;
		list += "</a></li>\n";
	}
	list += "</ul>\n";

	response.setStatus(HttpStatus::HTTP_OK);
	response.setHeader("Content-Type", "text/html; charset=utf-8");
	response.setBody(htmlPage("Index of " + request.uri().path(), list));
	return (COMPLETE);
}

StaticHandler::Outcome	StaticHandler::deliver(const Request &request,
	Response &response, const File &file, const std::string &path) const
{
	const std::string	etag("\"" + Str::fromUnsigned(
			static_cast<unsigned long>(file.size())) + "-"
			+ Str::fromUnsigned(static_cast<unsigned long>(
				file.modified())) + "\"");
	std::string			condition;

	response.setHeader("ETag", etag);
	if (file.modified() > 0)
	{
		response.setHeader("Last-Modified",
			HttpDate::format(file.modified()));
	}
	if (request.headers().get("If-None-Match", condition)
		&& (Str::trim(condition) == "*" || etagMatches(condition, etag)))
	{
		response.setStatus(HttpStatus::HTTP_NOT_MODIFIED);
		return (COMPLETE);
	}
	response.setStatus(HttpStatus::HTTP_OK);
	response.setHeader("Content-Type", Mime::forPath(path));
	response.setHeader("Content-Length",
		Str::fromUnsigned(static_cast<unsigned long>(file.size())));
	return (STREAM);
}

void	StaticHandler::error(const ServerConfig &server,
	const Location &location, unsigned status, Response &response) const
{
	std::string	configured;
	std::string	body;
	std::string	contentType;

	if (location.errorPage(static_cast<int>(status), configured))
	{
		loadErrorPage(server, configured, body, contentType);
	}
	if (body.empty())
	{
		const std::string	reason(HttpStatus::reason(status));

		body = htmlPage(Str::fromUnsigned(
					static_cast<unsigned long>(status)) + " " + reason,
				"<p>The server could not complete this request.</p>\n");
		contentType = "text/html; charset=utf-8";
	}
	response.setStatus(status);
	response.setHeader("Content-Type", contentType);
	response.setBody(body);
}

bool	StaticHandler::loadErrorPage(const ServerConfig &server,
	const std::string &configured, std::string &body,
	std::string &contentType) const
{
	std::string	path;

	try
	{
		const Uri	uri(configured);

		if (!PathResolver::join(server.root(), uri.segments(), path)
			|| !File::isContained(server.root(), path))
		{
			return (false);
		}
	}
	catch (const UriError &)
	{
		return (false);
	}

	File	file;

	if (file.openRead(path) != File::OPENED)
	{
		return (false);
	}

	char		buffer[READ_CHUNK];
	std::string	contents;

	for (;;)
	{
		const std::size_t	count = file.read(buffer, sizeof(buffer));

		if (count == 0)
		{
			break;
		}
		if (contents.size() + count > ERROR_PAGE_LIMIT)
		{
			return (false);
		}
		contents.append(buffer, count);
	}
	body = contents;
	contentType = Mime::forPath(path);
	return (true);
}
