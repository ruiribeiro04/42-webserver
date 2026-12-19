#include "test_framework.hpp"
#include "util/Str.hpp"

#include <limits>
#include <string>
#include <vector>

namespace str = webserv::util::str;

TEST(str, trim_removes_edges_only)
{
	CHECK_EQ(std::string("x"), str::trim("  x  "));
	CHECK_EQ(std::string("x"), str::trim("\t\r\nx\r\n\t"));
	CHECK_EQ(std::string("a b"), str::trim(" a b "));
	CHECK_EQ(std::string(""), str::trim(" \t\r\n "));
	CHECK_EQ(std::string(""), str::trim(""));
}

TEST(str, trim_does_not_touch_vertical_tab)
{
	CHECK_EQ(std::string("\vx\v"), str::trim("\vx\v"));
}

TEST(str, trim_long_input)
{
	const std::string	padding(10000, ' ');
	const std::string	value = padding + "core" + padding;

	CHECK_EQ(std::string("core"), str::trim(value));
}

TEST(str, lower_ascii_changes_only_letters)
{
	std::string	input;

	for (std::size_t value = 0; value < 256; ++value)
		input.push_back(static_cast<char>(value));
	const std::string	lowered = str::toLowerAscii(input);

	CHECK_EQ(input.size(), lowered.size());
	for (std::size_t value = 0; value < 256; ++value)
	{
		unsigned char	expected = static_cast<unsigned char>(value);
		if (expected >= 'A' && expected <= 'Z')
			expected = static_cast<unsigned char>(expected + ('a' - 'A'));
		CHECK_EQ(static_cast<unsigned int>(expected),
			static_cast<unsigned int>(static_cast<unsigned char>(lowered[value])));
	}
}

TEST(str, upper_ascii_changes_only_letters)
{
	const std::string	input("aZ09-azAZ_[]`{|}~");
	const std::string	expected("AZ09-AZAZ_[]`{|}~");

	CHECK_EQ(expected, str::toUpperAscii(input));
}

TEST(str, equals_ignore_case)
{
	CHECK(str::equalsIgnoreCase("Content-Length", "content-length"));
	CHECK(str::equalsIgnoreCase("", ""));
	CHECK(!str::equalsIgnoreCase("a", "ab"));
	CHECK(!str::equalsIgnoreCase("a", "b"));
}

TEST(str, equals_ignore_case_is_ascii_only)
{
	// U+00C9 vs U+00E9: UTF-8 bytes differ, and folding must not touch them.
	CHECK(!str::equalsIgnoreCase("\xC3\x89", "\xC3\xA9"));
}

TEST(str, starts_and_ends_with)
{
	CHECK(str::startsWith("/api/v1", "/api"));
	CHECK(str::startsWith("abc", "abc"));
	CHECK(!str::startsWith("abc", "abcd"));
	CHECK(str::endsWith("index.html", ".html"));
	CHECK(str::endsWith("abc", "abc"));
	CHECK(!str::endsWith("abc", "bcde"));
	CHECK(str::endsWith("", ""));
}

TEST(str, split_preserves_empty_fields)
{
	std::vector<std::string>	parts = str::split("a,b,c", ',');

	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string("a"), parts[0]);
	CHECK_EQ(std::string("b"), parts[1]);
	CHECK_EQ(std::string("c"), parts[2]);

	parts = str::split("a,,b", ',');
	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string(""), parts[1]);

	parts = str::split(",a,", ',');
	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string(""), parts[0]);
	CHECK_EQ(std::string(""), parts[2]);

	parts = str::split("", ',');
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(std::string(""), parts[0]);

	parts = str::split("no-delimiter", ',');
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(std::string("no-delimiter"), parts[0]);
}

TEST(str, parse_unsigned_valid)
{
	unsigned long	result = 999;

	CHECK(str::parseUnsigned("0", result));
	CHECK_EQ(0UL, result);
	CHECK(str::parseUnsigned("007", result));
	CHECK_EQ(7UL, result);
	CHECK(str::parseUnsigned(str::fromUnsigned(std::numeric_limits<unsigned long>::max()), result));
	CHECK_EQ(std::numeric_limits<unsigned long>::max(), result);
}

TEST(str, parse_unsigned_rejects_malformed_input)
{
	unsigned long	result = 42;

	CHECK(!str::parseUnsigned("", result));
	CHECK(!str::parseUnsigned("+1", result));
	CHECK(!str::parseUnsigned("-1", result));
	CHECK(!str::parseUnsigned(" 1", result));
	CHECK(!str::parseUnsigned("1 ", result));
	CHECK(!str::parseUnsigned("1x", result));
	CHECK(!str::parseUnsigned("0x10", result));
	CHECK(!str::parseUnsigned("1.0", result));
	CHECK(!str::parseUnsigned("1\n", result));
	CHECK_EQ(42UL, result);
}

TEST(str, parse_unsigned_detects_overflow)
{
	unsigned long		result = 7;
	const std::string	overflow = str::fromUnsigned(
		std::numeric_limits<unsigned long>::max()) + "0";

	CHECK(!str::parseUnsigned(overflow, result));
	CHECK_EQ(7UL, result);
}

TEST(str, parse_size_accepts_units)
{
	unsigned long	result = 0;

	CHECK(str::parseSize("0", result));
	CHECK_EQ(0UL, result);
	CHECK(str::parseSize("1024", result));
	CHECK_EQ(1024UL, result);
	CHECK(str::parseSize("1k", result));
	CHECK_EQ(1024UL, result);
	CHECK(str::parseSize("1K", result));
	CHECK_EQ(1024UL, result);
	CHECK(str::parseSize("10m", result));
	CHECK_EQ(10UL * 1024UL * 1024UL, result);
	CHECK(str::parseSize("2G", result));
	CHECK_EQ(2UL * 1024UL * 1024UL * 1024UL, result);
}

TEST(str, parse_size_rejects_malformed_input)
{
	unsigned long	result = 3;

	CHECK(!str::parseSize("", result));
	CHECK(!str::parseSize("k", result));
	CHECK(!str::parseSize("1kb", result));
	CHECK(!str::parseSize("1 k", result));
	CHECK(!str::parseSize("1.5m", result));
	CHECK(!str::parseSize("-1k", result));
	CHECK(!str::parseSize("1kk", result));
	CHECK(!str::parseSize(" 1k", result));
	CHECK_EQ(3UL, result);
}

TEST(str, parse_size_detects_overflow)
{
	unsigned long		result = 5;
	const std::string	overflow = str::fromUnsigned(
		std::numeric_limits<unsigned long>::max()) + "g";

	CHECK(!str::parseSize(overflow, result));
	CHECK_EQ(5UL, result);
}

TEST(str, from_unsigned_round_trip)
{
	CHECK_EQ(std::string("0"), str::fromUnsigned(0));
	CHECK_EQ(std::string("42"), str::fromUnsigned(42UL));
	CHECK_EQ(str::fromUnsigned(std::numeric_limits<unsigned long>::max()),
		str::fromUnsigned(std::numeric_limits<unsigned long>::max()));
}
