#include "http/Upload.hpp"

#include "http/HttpError.hpp"
#include "http/Multipart.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <cstdio>

#include <fcntl.h>
#include <unistd.h>

static const std::size_t MAX_NAME_SIZE = 255;

static std::string findFreeName(const std::string &directory)
{
	unsigned long number = 1;

	while (fileExists(joinPath(directory, "upload_" + toString(number))))
		++number;
	return "upload_" + toString(number);
}

static bool isValidName(const std::string &name)
{
	return !name.empty() && name != "." && name != ".." && name.size() <= MAX_NAME_SIZE &&
		!hasControlCharacter(name);
}

static bool writeAll(int fd, const std::string &content)
{
	std::size_t written = 0;

	while (written < content.size())
	{
		const ssize_t count = write(fd, content.data() + written, content.size() - written);

		if (count <= 0)
			return false;
		written += static_cast<std::size_t>(count);
	}
	return true;
}

static void saveFile(const UploadedFile &file, const std::string &directory)
{
	const std::string path = joinPath(directory, file.name);

	if (!isValidName(file.name))
		throw HttpError(400);
	if (fileExists(path))
		throw HttpError(409);

	const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);

	if (fd == -1)
		throw HttpError(500);

	const bool isComplete = writeAll(fd, file.content);

	if (close(fd) != 0 || !isComplete)
	{
		std::remove(path.c_str());
		throw HttpError(500);
	}
}

static std::vector<UploadedFile> filesOfForm(const Request &request)
{
	std::vector<UploadedFile> files = parseMultipart(request.header("content-type"), request.body);

	if (files.empty())
		throw HttpError(400);
	for (std::size_t i = 0; i < files.size(); ++i)
		files[i].name.erase(0, files[i].name.find_last_of("/\\") + 1);
	return files;
}

static std::vector<UploadedFile> fileOfPlainBody(const Request &request, const Location &location)
{
	UploadedFile file;

	file.name = fileNameOf(request.path.substr(location.path.size()));
	file.content = request.body;
	if (file.name.empty())
		file.name = findFreeName(location.uploadStore);
	return std::vector<UploadedFile>(1, file);
}

Response storeUpload(const Request &request, const Location &location)
{
	const std::string &directory = location.uploadStore;

	if (directory.empty() || access(directory.c_str(), W_OK) != 0)
		throw HttpError(403);

	const std::string contentType = toLower(request.header("content-type"));
	const bool isForm = startsWith(contentType, "multipart/form-data");
	const std::vector<UploadedFile> files =
		isForm ? filesOfForm(request) : fileOfPlainBody(request, location);
	Response response(201);

	response.addHeader("Content-Type", "text/plain");
	response.body = "stored:\n";
	for (std::size_t i = 0; i < files.size(); ++i)
	{
		saveFile(files[i], directory);
		response.body += "- " + files[i].name + "\n";
	}
	return response;
}
