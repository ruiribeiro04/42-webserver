#ifndef WEBSERV_UTIL_STR_HPP
# define WEBSERV_UTIL_STR_HPP

# include <string>
# include <vector>

namespace webserv
{
namespace util
{
namespace str
{

// Trims spaces, tabs, carriage returns and newlines from both ends.
std::string	trim(const std::string &value);

// ASCII-only case folding. Locale independent on purpose: HTTP tokens are
// ASCII and the server must behave identically under any locale.
std::string	toLowerAscii(const std::string &value);
std::string	toUpperAscii(const std::string &value);

bool	equalsIgnoreCase(const std::string &left, const std::string &right);
bool	startsWith(const std::string &value, const std::string &prefix);
bool	endsWith(const std::string &value, const std::string &suffix);

// Splits on a single delimiter, preserving empty fields ("a,,b" -> 3 fields).
std::vector<std::string>	split(const std::string &value, char delimiter);

// Strict unsigned decimal parsing: digits only, no sign, no spaces, no
// overflow. The output is untouched on failure.
bool	parseUnsigned(const std::string &value, unsigned long &result);

// Parses a size with an optional k/m/g suffix (1024-based, case-insensitive),
// as used by client_max_body_size. No spaces, no fractions, no overflow.
bool	parseSize(const std::string &value, unsigned long &result);

std::string	fromUnsigned(unsigned long value);

} // namespace str
} // namespace util
} // namespace webserv

#endif
