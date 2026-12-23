#include "PercentCodec.hpp"
#include "UriError.hpp"

static int	hexValue(char character)
{
	if (character >= '0' && character <= '9')
	{
		return (character - '0');
	}
	if (character >= 'a' && character <= 'f')
	{
		return (character - 'a' + 10);
	}
	if (character >= 'A' && character <= 'F')
	{
		return (character - 'A' + 10);
	}
	return (-1);
}

static std::string	decodeImpl(const std::string &input, bool plusIsSpace)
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
			{
				throw UriError("truncated percent-encoding");
			}
			const int	high = hexValue(input[index + 1]);
			const int	low = hexValue(input[index + 2]);

			if (high < 0 || low < 0)
			{
				throw UriError("invalid percent-encoding");
			}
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
	return (output);
}

std::string	PercentCodec::decode(const std::string &input)
{
	return (decodeImpl(input, false));
}

std::string	PercentCodec::decodeQueryComponent(const std::string &input)
{
	return (decodeImpl(input, true));
}

static bool	isUnreserved(unsigned char byte)
{
	return ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')
		|| (byte >= '0' && byte <= '9') || byte == '-' || byte == '.'
		|| byte == '_' || byte == '~');
}

static std::string	encodeImpl(const std::string &input, bool keepSlash)
{
	static const char	HEX[] = "0123456789ABCDEF";
	std::string			output;

	output.reserve(input.size());
	for (std::size_t index = 0; index < input.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(input[index]);

		if (isUnreserved(byte) || (keepSlash && byte == '/'))
		{
			output.push_back(static_cast<char>(byte));
		}
		else
		{
			output.push_back('%');
			output.push_back(HEX[byte / 16U]);
			output.push_back(HEX[byte % 16U]);
		}
	}
	return (output);
}

std::string	PercentCodec::encode(const std::string &input)
{
	return (encodeImpl(input, false));
}

std::string	PercentCodec::encodePath(const std::string &input)
{
	return (encodeImpl(input, true));
}

void	PercentCodec::ensureNoControlCharacters(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte < 0x20U || byte == 0x7FU)
		{
			throw UriError("control character in decoded component");
		}
	}
}
