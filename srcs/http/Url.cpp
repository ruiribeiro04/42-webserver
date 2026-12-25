#include "http/Url.hpp"

#include "http/HttpError.hpp"
#include "utils/Text.hpp"

#include <sstream>

std::string percentDecode(const std::string &text)
{
	std::string result;

	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] != '%')
		{
			result += text[i];
			continue;
		}
		const std::string digits = text.substr(i + 1, 2);
		unsigned long value = 0;

		if (digits.size() != 2 || !parseNumber(digits, 16, value))
			throw HttpError(400);
		result += static_cast<char>(value);
		i += 2;
	}
	return result;
}

std::string percentEncode(const std::string &text)
{
	const std::string safe = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
							 "abcdefghijklmnopqrstuvwxyz0123456789-._~/";
	const std::string digits = "0123456789ABCDEF";
	std::string result;

	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (safe.find(text[i]) != std::string::npos)
		{
			result += text[i];
			continue;
		}
		const unsigned char byte = static_cast<unsigned char>(text[i]);

		result += '%';
		result += digits[byte / 16];
		result += digits[byte % 16];
	}
	return result;
}

std::string normalizePath(const std::string &path)
{
	std::istringstream stream(path);
	std::string segment;
	std::string result;

	while (std::getline(stream, segment, '/'))
	{
		if (segment == "..")
			throw HttpError(400);
		if (!segment.empty() && segment != ".")
			result += "/" + segment;
	}
	if (result.empty() || endsWith(path, "/"))
		result += "/";
	return result;
}
