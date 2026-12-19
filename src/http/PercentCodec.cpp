#include "http/PercentCodec.hpp"
#include "http/UriError.hpp"

namespace webserv
{
namespace http
{

namespace
{

int	hexValue(char character)
{
	if (character >= '0' && character <= '9')
		return character - '0';
	if (character >= 'a' && character <= 'f')
		return character - 'a' + 10;
	if (character >= 'A' && character <= 'F')
		return character - 'A' + 10;
	return -1;
}

std::string	decodeImpl(const std::string &input, bool plusIsSpace)
{
	std::string	output;
	std::size_t	index = 0;

	output.reserve(input.size());
	while (index < input.size())
	{
		const char	character = input[index];

		if (character == '%')
		{
			if (index + 2 >= input.size())
				throw UriError("truncated percent-encoding");
			const int	high = hexValue(input[index + 1]);
			const int	low = hexValue(input[index + 2]);

			if (high < 0 || low < 0)
				throw UriError("invalid percent-encoding");
			output.push_back(static_cast<char>(high * 16 + low));
			index += 3;
		}
		else if (plusIsSpace && character == '+')
		{
			output.push_back(' ');
			++index;
		}
		else
		{
			output.push_back(character);
			++index;
		}
	}
	return output;
}

} // namespace

std::string PercentCodec::decode(const std::string &input)
{
	return decodeImpl(input, false);
}

std::string PercentCodec::decodeQueryComponent(const std::string &input)
{
	return decodeImpl(input, true);
}

void PercentCodec::ensureNoControlCharacters(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte < 0x20U || byte == 0x7FU)
			throw UriError("control character in decoded component");
	}
}

} // namespace http
} // namespace webserv
