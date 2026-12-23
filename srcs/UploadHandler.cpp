#include "UploadHandler.hpp"
#include "Directory.hpp"
#include "File.hpp"
#include "Multipart.hpp"
#include "PathResolver.hpp"
#include "Query.hpp"
#include "Str.hpp"
#include "UriError.hpp"

# include <cstddef>
# include <string>
# include <vector>

# include <unistd.h>

static std::string	lastSegment(const Request &request)
{
	const std::vector<std::string>	&segments = request.uri().segments();

	if (segments.empty())
	{
		return ("");
	}
	return (segments[segments.size() - 1]);
}

UploadHandler::UploadHandler(void)
{
}

UploadHandler::UploadHandler(const UploadHandler &other)
{
	(void)other;
}

UploadHandler &UploadHandler::operator=(const UploadHandler &other)
{
	(void)other;
	return (*this);
}

UploadHandler::~UploadHandler(void)
{
}

bool	UploadHandler::safeFileName(const std::string &raw, std::string &clean)
{
	std::string			base = raw;
	const std::size_t	slash = raw.find_last_of("/\\");

	if (slash != std::string::npos)
	{
		base = raw.substr(slash + 1);
	}
	if (base.empty() || base == "." || base == ".."
		|| base.size() > PathResolver::MAX_SEGMENT_LENGTH)
	{
		return (false);
	}
	if (Str::containsControl(base))
	{
		return (false);
	}
	clean = base;
	return (true);
}

UploadHandler::Outcome	UploadHandler::store(const Request &request,
	const Location &location, std::vector<std::string> &saved) const
{
	std::string	contentType;

	saved.clear();
	if (request.headers().get("content-type", contentType)
		&& Multipart::isMultipart(contentType))
	{
		return (storeMultipart(request, location, contentType, saved));
	}
	return (storeBody(request, location, saved));
}

UploadHandler::Outcome	UploadHandler::storeMultipart(const Request &request,
	const Location &location, const std::string &contentType,
	std::vector<std::string> &saved) const
{
	const std::string	boundary = Multipart::boundary(contentType);
	Multipart::Parts	parts;
	std::string			directory;

	Multipart::parse(request.body(), boundary, parts);
	if (parts.empty())
	{
		return (BAD_REQUEST);
	}
	if (!targetFor(request, location, true, directory))
	{
		return (FORBIDDEN);
	}
	const std::string	jail = location.hasUploadStore()
		? location.uploadStore() : location.root();

	for (std::size_t index = 0; index < parts.size(); ++index)
	{
		std::string	name;

		if (!safeFileName(parts[index].filename, name))
		{
			return (BAD_REQUEST);
		}
		const Outcome	result = writeFile(jail, directory + "/" + name,
				parts[index].data);

		if (result != OK)
		{
			return (result);
		}
		saved.push_back(name);
	}
	return (OK);
}

UploadHandler::Outcome	UploadHandler::storeBody(const Request &request,
	const Location &location, std::vector<std::string> &saved) const
{
	std::string	directory;
	std::string	leaf = request.uri().endsWithSlash() ? ""
			: lastSegment(request);

	if (leaf.empty() && request.uri().hasQuery())
	{
		try
		{
			const Query	query(request.uri().query());

			query.get("filename", leaf);
		}
		catch (const UriError &)
		{
			return (BAD_REQUEST);
		}
	}
	std::string	name;

	if (!safeFileName(leaf, name))
	{
		return (BAD_REQUEST);
	}
	if (!targetFor(request, location, false, directory))
	{
		return (FORBIDDEN);
	}
	const std::string	jail = location.hasUploadStore()
		? location.uploadStore() : location.root();
	const Outcome	result = writeFile(jail, directory + "/" + name,
			request.body());

	if (result != OK)
	{
		return (result);
	}
	saved.push_back(name);
	return (OK);
}

bool	UploadHandler::targetFor(const Request &request,
	const Location &location, bool multipart, std::string &directory) const
{
	std::string	path;

	if (!PathResolver::join(location.root(), request.uri().segments(), path))
	{
		return (false);
	}
	if (location.hasUploadStore())
	{
		if (::access(location.uploadStore().c_str(), W_OK) != 0)
		{
			return (false);
		}
		directory = location.uploadStore();
		return (true);
	}
	if (multipart)
	{
		Directory	probe;
		bool		isDirectory;

		if (request.uri().endsWithSlash())
		{
			isDirectory = true;
		}
		else
		{
			isDirectory = probe.open(path);
		}
		directory = isDirectory ? path : Str::parentPath(path);
		return (true);
	}
	directory = Str::parentPath(path);
	return (true);
}

UploadHandler::Outcome	UploadHandler::writeFile(const std::string &jail,
	const std::string &path, const std::string &data) const
{
	File	file;

	if (!File::isContained(jail, path))
	{
		return (FORBIDDEN);
	}
	switch (file.create(path))
	{
	case File::OPENED:
		try
		{
			file.write(data);
		}
		catch (...)
		{
			file.close();
			File::erase(path);
			throw;
		}
		return (OK);
	case File::EXISTS:
		return (CONFLICT);
	case File::DIRECTORY:
		return (CONFLICT);
	case File::MISSING:
		return (NOT_FOUND);
	case File::DENIED:
		return (FORBIDDEN);
	case File::FAILED:
		return (FAILED);
	}
	return (FAILED);
}

UploadHandler::Outcome	UploadHandler::remove(const Request &request,
	const Location &location) const
{
	std::string	path;

	if (!PathResolver::join(location.root(), request.uri().segments(), path))
	{
		return (NOT_FOUND);
	}
	if (!File::isContained(location.root(), path))
	{
		return (FORBIDDEN);
	}
	File	file;

	switch (file.openRead(path))
	{
	case File::OPENED:
		break;
	case File::DIRECTORY:
		return (CONFLICT);
	case File::MISSING:
		return (NOT_FOUND);
	case File::DENIED:
		return (FORBIDDEN);
	case File::EXISTS:
	case File::FAILED:
		return (FAILED);
	}
	file.close();
	if (!File::erase(path))
	{
		return (FAILED);
	}
	return (OK);
}
