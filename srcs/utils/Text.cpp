#include "utils/Text.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <sstream>

std::string toString(unsigned long value)
{
	std::ostringstream stream;

	stream << value;
	return stream.str();
}

std::string toLower(const std::string &text)
{
	std::string result = text;

	for (std::size_t i = 0; i < result.size(); ++i)
	{
		const unsigned char letter = static_cast<unsigned char>(result[i]);

		result[i] = static_cast<char>(std::tolower(letter));
	}
	return result;
}

std::string trim(const std::string &text)
{
	const char *const blanks = " \t\r\n";
	const std::size_t first = text.find_first_not_of(blanks);

	if (first == std::string::npos)
		return "";
	return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

bool startsWith(const std::string &text, const std::string &prefix)
{
	return text.compare(0, prefix.size(), prefix) == 0;
}

bool hasControlCharacter(const std::string &text)
{
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		const unsigned char letter = static_cast<unsigned char>(text[i]);

		if (std::iscntrl(letter) && letter != '\t')
			return true;
	}
	return false;
}

bool endsWith(const std::string &text, const std::string &suffix)
{
	return text.size() >= suffix.size() &&
		text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static unsigned long digitValue(char character)
{
	const std::string digits = "0123456789abcdef";
	const int letter = std::tolower(static_cast<unsigned char>(character));

	return std::min(digits.find(static_cast<char>(letter)), digits.size());
}

bool parseNumber(const std::string &text, unsigned long base, unsigned long &result)
{
	const unsigned long maximum = std::numeric_limits<unsigned long>::max();
	unsigned long number = 0;

	if (text.empty())
		return false;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		const unsigned long digit = digitValue(text[i]);

		if (digit >= base || number > (maximum - digit) / base)
			return false;
		number = number * base + digit;
	}
	result = number;
	return true;
}
