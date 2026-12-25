#ifndef MULTIPART_HPP
#define MULTIPART_HPP

#include <string>
#include <vector>

struct UploadedFile
{
	std::string name;
	std::string content;
};

std::vector<UploadedFile> parseMultipart(const std::string &contentType, const std::string &body);

#endif
