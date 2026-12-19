#include "HttpDate.hpp"
#include "Error.hpp"

# include <iomanip>
# include <sstream>

static const char *const	WEEKDAYS[7] = {
	"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
};

static const char *const	MONTHS[12] = {
	"Jan", "Feb", "Mar", "Apr", "May", "Jun",
	"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

std::string	HttpDate::format(std::time_t when)
{
	const std::tm	*utc = std::gmtime(&when);
	std::tm			brokenDown;

	if (utc == NULL)
	{
		throw Error("HttpDate: gmtime returned NULL");
	}
	brokenDown = *utc;
	if (brokenDown.tm_wday < 0 || brokenDown.tm_wday > 6
		|| brokenDown.tm_mon < 0 || brokenDown.tm_mon > 11)
	{
		throw Error("HttpDate: gmtime returned an invalid date");
	}

	std::ostringstream	out;

	out << WEEKDAYS[brokenDown.tm_wday] << ", "
		<< std::setfill('0') << std::setw(2) << brokenDown.tm_mday << " "
		<< MONTHS[brokenDown.tm_mon] << " "
		<< std::setw(4) << brokenDown.tm_year + 1900 << " "
		<< std::setw(2) << brokenDown.tm_hour << ":"
		<< std::setw(2) << brokenDown.tm_min << ":"
		<< std::setw(2) << brokenDown.tm_sec << " GMT";
	return (out.str());
}
