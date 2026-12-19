#ifndef WEBSERV_UTIL_HTTPDATE_HPP
# define WEBSERV_UTIL_HTTPDATE_HPP

# include <ctime>
# include <string>

namespace webserv
{
namespace util
{

// IMF-fixdate formatter: "Sun, 06 Nov 1994 08:49:37 GMT".
// Weekday and month names come from const tables instead of strftime, so the
// output never depends on the process locale.
class HttpDate
{
public:
	static std::string	format(std::time_t when);

private:
	HttpDate();
};

} // namespace util
} // namespace webserv

#endif
