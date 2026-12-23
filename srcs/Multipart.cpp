#include "Multipart.hpp"
#include "HttpError.hpp"
#include "HttpStatus.hpp"
#include "Str.hpp"

# include <cstddef>
# include <string>

const std::size_t	Multipart::MAX_PARTS = 32;
const std::size_t	Multipart::MAX_PART_HEADER = 8192;

static std::size_t	findIgnoreCase(const std::string &haystack,
	const std::string &needle, std::size_t from)
{
	const std::string	lowerHaystack = Str::toLowerAscii(haystack);
	const std::string	lowerNeedle = Str::toLowerAscii(needle);
	const std::size_t	position = lowerHaystack.find(lowerNeedle, from);

	return (position == std::string::npos ? std::string::npos
		: position);
}

static std::string	unquote(const std::string &value)
{
	std::string	trimmed = Str::trim(value);

	if (trimmed.size() >= 2 && trimmed[0] == '"'
		&& trimmed[trimmed.size() - 1] == '"')
	{
		return (trimmed.substr(1, trimmed.size() - 2));
	}
	return (trimmed);
}

static std::string	headerValue(const std::string &block,
	const std::string &name)
{
	std::size_t	lineStart = 0;

	while (lineStart < block.size())
	{
		std::size_t	lineEnd = block.find("\r\n", lineStart);

		if (lineEnd == std::string::npos)
		{
			lineEnd = block.size();
		}
		const std::string	line = block.substr(lineStart,
				lineEnd - lineStart);
		const std::size_t	colon = line.find(':');

		if (colon != std::string::npos
			&& Str::equalsIgnoreCase(Str::trim(line.substr(0, colon)), name))
		{
			return (Str::trim(line.substr(colon + 1)));
		}
		lineStart = lineEnd + 2;
	}
	return ("");
}

bool	Multipart::isMultipart(const std::string &contentType)
{
	const std::string	lower = Str::toLowerAscii(Str::trim(contentType));

	return (Str::startsWith(lower, "multipart/form-data"));
}

std::string	Multipart::boundary(const std::string &contentType)
{
	const std::size_t	position = findIgnoreCase(contentType, "boundary=", 0);

	if (position == std::string::npos)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"multipart body without boundary");
	}
	std::string	value = contentType.substr(position + 9);
	const std::size_t	semicolon = value.find(';');

	if (semicolon != std::string::npos)
	{
		value = value.substr(0, semicolon);
	}
	value = unquote(value);
	if (value.empty() || value.size() > 200
		|| value.find('\r') != std::string::npos
		|| value.find('\n') != std::string::npos)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"invalid multipart boundary");
	}
	return (value);
}

bool	Multipart::filenameOf(const std::string &disposition,
	std::string &filename)
{
	const std::size_t	position = findIgnoreCase(disposition, "filename=", 0);

	if (position == std::string::npos)
	{
		return (false);
	}
	std::string	value = disposition.substr(position + 9);
	std::size_t	end;

	if (!value.empty() && value[0] == '"')
	{
		end = value.find('"', 1);
		if (end == std::string::npos)
		{
			return (false);
		}
		filename = value.substr(1, end - 1);
		return (!filename.empty());
	}
	end = value.find(';');
	if (end == std::string::npos)
	{
		end = value.size();
	}
	filename = Str::trim(value.substr(0, end));
	return (!filename.empty());
}

void	Multipart::parse(const std::string &body, const std::string &boundary,
	Parts &parts)
{
	const std::string	delimiter = "--" + boundary;
	std::size_t			position = 0;
	std::size_t			seen = 0;

	parts.clear();
	if (body.compare(0, delimiter.size(), delimiter) != 0)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"multipart body does not start with the boundary");
	}
	for (;;)
	{
		position += delimiter.size();
		if (body.compare(position, 2, "--") == 0)
		{
			position += 2;
			if (body.compare(position, 2, "\r\n") == 0)
			{
				position += 2;
			}
			if (position != body.size())
			{
				throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
					"data after the final multipart boundary");
			}
			return;
		}
		if (body.compare(position, 2, "\r\n") != 0)
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"malformed multipart boundary line");
		}
		position += 2;
		const std::size_t	headerEnd = body.find("\r\n\r\n", position);

		if (headerEnd == std::string::npos
			|| headerEnd - position > MAX_PART_HEADER)
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"malformed multipart part headers");
		}
		const std::string	headers = body.substr(position,
				headerEnd - position);

		position = headerEnd + 4;
		const std::size_t	end = body.find("\r\n" + delimiter, position);

		if (end == std::string::npos)
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"unterminated multipart part");
		}
		++seen;
		if (seen > MAX_PARTS)
		{
			throw HttpError(HttpStatus::HTTP_CONTENT_TOO_LARGE,
				"too many multipart parts");
		}
		Part	part;

		part.disposition = headerValue(headers, "content-disposition");
		part.contentType = headerValue(headers, "content-type");
		if (filenameOf(part.disposition, part.filename))
		{
			part.data.assign(body, position, end - position);
			parts.push_back(part);
		}
		position = end + 2;
	}
}
