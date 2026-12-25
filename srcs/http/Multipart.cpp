#include "http/Multipart.hpp"

#include "http/HttpError.hpp"
#include "utils/Text.hpp"

static std::string findParameter(const std::string &text, const std::string &name)
{
	const std::size_t position = toLower(text).find(name + "=");

	if (position == std::string::npos)
		return "";

	const std::string value = text.substr(position + name.size() + 1);

	if (startsWith(value, "\""))
		return value.substr(1, value.find('"', 1) - 1);
	return trim(value.substr(0, value.find_first_of(";\r\n")));
}

static UploadedFile parsePart(const std::string &part)
{
	const std::size_t headersEnd = part.find("\r\n\r\n");
	UploadedFile file;

	if (headersEnd == std::string::npos)
		throw HttpError(400);
	file.name = findParameter(part.substr(0, headersEnd), "filename");
	file.content = part.substr(headersEnd + 4);
	return file;
}

std::vector<UploadedFile> parseMultipart(const std::string &contentType, const std::string &body)
{
	const std::string boundary = findParameter(contentType, "boundary");
	const std::string delimiter = "\r\n--" + boundary;
	std::vector<UploadedFile> files;

	if (boundary.empty() || !startsWith(body, "--" + boundary))
		throw HttpError(400);

	std::size_t start = delimiter.size() - 2;

	while (body.compare(start, 2, "--") != 0)
	{
		const std::size_t end = body.find(delimiter, start);

		if (end == std::string::npos)
			throw HttpError(400);

		const UploadedFile file = parsePart(body.substr(start, end - start));

		if (!file.name.empty())
			files.push_back(file);
		start = end + delimiter.size();
	}
	return files;
}
