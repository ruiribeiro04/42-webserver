#ifndef WEBSERV_STR_HPP
# define WEBSERV_STR_HPP

# include <string>
# include <vector>

// ASCII string helpers. Locale independent on purpose: HTTP tokens are ASCII
// and the server must behave identically under any locale.
class Str
{
public:
	// Trims spaces, tabs, carriage returns and newlines from both ends.
	static std::string	trim(const std::string &value);

	static std::string	toLowerAscii(const std::string &value);
	static std::string	toUpperAscii(const std::string &value);

	static bool	equalsIgnoreCase(const std::string &left,
			const std::string &right);
	static bool	startsWith(const std::string &value,
			const std::string &prefix);
	static bool	endsWith(const std::string &value,
			const std::string &suffix);

	// Splits on a single delimiter, preserving empty fields
	// ("a,,b" -> 3 fields).
	static std::vector<std::string>	split(const std::string &value,
			char delimiter);

	// Strict unsigned decimal parsing: digits only, no sign, no spaces, no
	// overflow. The output is untouched on failure.
	static bool	parseUnsigned(const std::string &value,
			unsigned long &result);
	static bool	parseSize(const std::string &value,
			unsigned long &result);
	static std::string	fromUnsigned(unsigned long value);

private:
	Str(void);
	Str(const Str &other);
	Str &operator=(const Str &other);
};

#endif
