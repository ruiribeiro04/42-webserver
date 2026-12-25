#include "http/RequestHandler.hpp"

#include "http/HttpError.hpp"
#include "http/Pages.hpp"
#include "http/Upload.hpp"
#include "http/Url.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <cstdio>
#include <sstream>

#include <sys/stat.h>
#include <unistd.h>

static bool matchesETag(const std::string &condition, const std::string &etag)
{
	std::istringstream list(condition);
	std::string candidate;

	if (condition == "*")
		return true;
	while (std::getline(list, candidate, ','))
	{
		candidate = trim(candidate);
		if (startsWith(candidate, "W/"))
			candidate.erase(0, 2);
		if (candidate == etag)
			return true;
	}
	return false;
}

RequestHandler::RequestHandler(
	const Request &request, const ServerConfig &server, const Location &location)
	: _request(request),
	  _server(server),
	  _location(location),
	  _filePath(findFile()),
	  _interpreter(findInterpreter())
{
}

std::string RequestHandler::findFile() const
{
	const std::string path = _location.filePathFor(_request.path);

	if (_request.method == "DELETE" || !endsWith(_request.path, "/") || !isDirectory(path))
		return path;
	for (std::size_t i = 0; i < _location.indexFiles.size(); ++i)
	{
		const std::string index = joinPath(path, _location.indexFiles[i]);

		if (isRegularFile(index))
			return index;
	}
	return path;
}

std::string RequestHandler::findInterpreter() const
{
	const std::string extension = extensionOf(_filePath);

	if (_location.cgiInterpreters.count(extension) == 0)
		return "";
	return _location.cgiInterpreters.find(extension)->second;
}

const std::string &RequestHandler::interpreter() const
{
	return _interpreter;
}

const std::string &RequestHandler::filePath() const
{
	return _filePath;
}

bool RequestHandler::isCgi() const
{
	const bool isAllowed = _location.allowsMethod(_request.method) && !_location.hasRedirect();

	return isAllowed && _request.method != "DELETE" && !_interpreter.empty();
}

Response RequestHandler::handle() const
{
	if (_location.hasRedirect())
		return makeRedirectResponse(_location.redirectStatus, _location.redirectTarget);
	if (!_location.allowsMethod(_request.method))
		return refuseMethod();
	if (_request.method == "POST")
		return storeUpload(_request, _location);
	if (_request.method == "DELETE")
		return deleteFile();
	if (isDirectory(_filePath))
		return serveDirectory();
	return serveFile();
}

Response RequestHandler::refuseMethod() const
{
	const std::set<std::string> &methods = _location.methods;
	std::set<std::string>::const_iterator method = methods.begin();
	std::string allowed = *method;

	for (++method; method != methods.end(); ++method)
		allowed += ", " + *method;

	Response response = makeErrorResponse(405, _server, _location);

	response.addHeader("Allow", allowed);
	return response;
}

Response RequestHandler::serveDirectory() const
{
	if (!endsWith(_request.path, "/"))
		return redirectToDirectory();
	if (!_location.autoindex)
		throw HttpError(403);
	return makeListingResponse(_request.path, _filePath);
}

Response RequestHandler::redirectToDirectory() const
{
	std::string target = percentEncode(_request.path) + "/";

	if (!_request.query.empty())
		target += "?" + _request.query;
	return makeRedirectResponse(301, target);
}

Response RequestHandler::serveFile() const
{
	struct stat info;

	if (stat(_filePath.c_str(), &info) != 0)
		throw HttpError(404);
	if (!S_ISREG(info.st_mode) || access(_filePath.c_str(), R_OK) != 0)
		throw HttpError(403);

	const std::size_t size = static_cast<std::size_t>(info.st_size);
	const std::size_t modified = static_cast<std::size_t>(info.st_mtime);
	const std::string etag = "\"" + toString(size) + "-" + toString(modified) + "\"";
	const bool clientHasIt = matchesETag(_request.header("if-none-match"), etag);
	Response response(clientHasIt ? 304 : 200);

	response.addHeader("ETag", etag);
	response.addHeader("Last-Modified", httpDate(info.st_mtime));
	if (!clientHasIt)
		response.setFile(_filePath, size);
	return response;
}

Response RequestHandler::deleteFile() const
{
	if (!fileExists(_filePath))
		throw HttpError(404);
	if (isDirectory(_filePath))
		throw HttpError(409);
	if (!isRegularFile(_filePath) || std::remove(_filePath.c_str()) != 0)
		throw HttpError(403);
	return Response(204);
}
