#include "test_framework.hpp"
#include "util/HttpDate.hpp"

#include <ctime>
#include <string>

namespace util = webserv::util;

TEST(http_date, formats_the_epoch)
{
	CHECK_EQ(std::string("Thu, 01 Jan 1970 00:00:00 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(0)));
}

TEST(http_date, formats_a_known_imf_fixdate)
{
	CHECK_EQ(std::string("Sun, 06 Nov 1994 08:49:37 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(784111777)));
}

TEST(http_date, formats_leap_day_2000)
{
	CHECK_EQ(std::string("Tue, 29 Feb 2000 00:00:00 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(951782400)));
}

TEST(http_date, formats_past_2038)
{
	CHECK_EQ(std::string("Tue, 19 Jan 2038 03:14:07 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(2147483647)));
}

TEST(http_date, pads_every_numeric_field)
{
	CHECK_EQ(std::string("Thu, 01 Jan 1970 00:00:01 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(1)));
	CHECK_EQ(std::string("Fri, 13 Feb 2009 23:31:30 GMT"),
		util::HttpDate::format(static_cast<std::time_t>(1234567890)));
}

TEST(http_date, weekdays_rotate_correctly)
{
	const char *const	expected[7] = {
		"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"
	};

	for (std::size_t day = 0; day < 7; ++day)
	{
		const std::string	formatted = util::HttpDate::format(
			static_cast<std::time_t>(day * 86400));
		CHECK_EQ(std::string(expected[day]), formatted.substr(0, 3));
		CHECK_EQ(static_cast<std::size_t>(29), formatted.size());
	}
}
