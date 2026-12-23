#include "test_framework.hpp"
#include "Str.hpp"
#include "support/TestRandom.hpp"

#include <limits>
#include <string>
#include <vector>

TEST(str, trim_removes_edges_only)
{
	CHECK_EQ(std::string("x"), Str::trim("  x  "));
	CHECK_EQ(std::string("x"), Str::trim("\t\r\nx\r\n\t"));
	CHECK_EQ(std::string("a b"), Str::trim(" a b "));
	CHECK_EQ(std::string(""), Str::trim(" \t\r\n "));
	CHECK_EQ(std::string(""), Str::trim(""));
}

TEST(str, trim_does_not_touch_vertical_tab)
{
	CHECK_EQ(std::string("\vx\v"), Str::trim("\vx\v"));
}

TEST(str, trim_long_input)
{
	const std::string	padding(10000, ' ');
	const std::string	value = padding + "core" + padding;

	CHECK_EQ(std::string("core"), Str::trim(value));
}

TEST(str, lower_ascii_changes_only_letters)
{
	std::string	input;

	for (std::size_t value = 0; value < 256; ++value)
	{
		input.push_back(static_cast<char>(value));
	}
	const std::string	lowered = Str::toLowerAscii(input);

	CHECK_EQ(input.size(), lowered.size());
	for (std::size_t value = 0; value < 256; ++value)
	{
		unsigned char	expected = static_cast<unsigned char>(value);
		unsigned int	actual;

		if (expected >= 'A' && expected <= 'Z')
		{
			expected = static_cast<unsigned char>(expected + ('a' - 'A'));
		}
		actual = static_cast<unsigned int>(
			static_cast<unsigned char>(lowered[value]));
		CHECK_EQ(static_cast<unsigned int>(expected), actual);
	}
}

TEST(str, upper_ascii_changes_only_letters)
{
	const std::string	input("aZ09-azAZ_[]`{|}~");
	const std::string	expected("AZ09-AZAZ_[]`{|}~");

	CHECK_EQ(expected, Str::toUpperAscii(input));
}

TEST(str, equals_ignore_case)
{
	CHECK(Str::equalsIgnoreCase("Content-Length", "content-length"));
	CHECK(Str::equalsIgnoreCase("", ""));
	CHECK(!Str::equalsIgnoreCase("a", "ab"));
	CHECK(!Str::equalsIgnoreCase("a", "b"));
}

TEST(str, equals_ignore_case_is_ascii_only)
{
	// U+00C9 vs U+00E9: UTF-8 bytes differ, and folding must not touch them.
	CHECK(!Str::equalsIgnoreCase("\xC3\x89", "\xC3\xA9"));
}

TEST(str, starts_and_ends_with)
{
	CHECK(Str::startsWith("/api/v1", "/api"));
	CHECK(Str::startsWith("abc", "abc"));
	CHECK(!Str::startsWith("abc", "abcd"));
	CHECK(Str::endsWith("index.html", ".html"));
	CHECK(Str::endsWith("abc", "abc"));
	CHECK(!Str::endsWith("abc", "bcde"));
	CHECK(Str::endsWith("", ""));
}

TEST(str, split_preserves_empty_fields)
{
	std::vector<std::string>	parts = Str::split("a,b,c", ',');

	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string("a"), parts[0]);
	CHECK_EQ(std::string("b"), parts[1]);
	CHECK_EQ(std::string("c"), parts[2]);

	parts = Str::split("a,,b", ',');
	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string(""), parts[1]);

	parts = Str::split(",a,", ',');
	CHECK_EQ(static_cast<std::size_t>(3), parts.size());
	CHECK_EQ(std::string(""), parts[0]);
	CHECK_EQ(std::string(""), parts[2]);

	parts = Str::split("", ',');
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(std::string(""), parts[0]);

	parts = Str::split("no-delimiter", ',');
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(std::string("no-delimiter"), parts[0]);
}

TEST(str, parse_unsigned_valid)
{
	unsigned long		result = 999;
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();

	CHECK(Str::parseUnsigned("0", result));
	CHECK_EQ(0UL, result);
	CHECK(Str::parseUnsigned("007", result));
	CHECK_EQ(7UL, result);
	CHECK(Str::parseUnsigned(Str::fromUnsigned(maximum), result));
	CHECK_EQ(maximum, result);
}

TEST(str, parse_unsigned_rejects_malformed_input)
{
	unsigned long	result = 42;

	CHECK(!Str::parseUnsigned("", result));
	CHECK(!Str::parseUnsigned("+1", result));
	CHECK(!Str::parseUnsigned("-1", result));
	CHECK(!Str::parseUnsigned(" 1", result));
	CHECK(!Str::parseUnsigned("1 ", result));
	CHECK(!Str::parseUnsigned("1x", result));
	CHECK(!Str::parseUnsigned("0x10", result));
	CHECK(!Str::parseUnsigned("1.0", result));
	CHECK(!Str::parseUnsigned("1\n", result));
	CHECK_EQ(42UL, result);
}

TEST(str, parse_unsigned_detects_overflow)
{
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();
	unsigned long		result = 7;
	const std::string	overflow = Str::fromUnsigned(maximum) + "0";

	CHECK(!Str::parseUnsigned(overflow, result));
	CHECK_EQ(7UL, result);
}

TEST(str, parse_size_accepts_units)
{
	unsigned long	result = 0;

	CHECK(Str::parseSize("0", result));
	CHECK_EQ(0UL, result);
	CHECK(Str::parseSize("1024", result));
	CHECK_EQ(1024UL, result);
	CHECK(Str::parseSize("1k", result));
	CHECK_EQ(1024UL, result);
	CHECK(Str::parseSize("1K", result));
	CHECK_EQ(1024UL, result);
	CHECK(Str::parseSize("10m", result));
	CHECK_EQ(10UL * 1024UL * 1024UL, result);
	CHECK(Str::parseSize("2G", result));
	CHECK_EQ(2UL * 1024UL * 1024UL * 1024UL, result);
}

TEST(str, parse_size_rejects_malformed_input)
{
	unsigned long	result = 3;

	CHECK(!Str::parseSize("", result));
	CHECK(!Str::parseSize("k", result));
	CHECK(!Str::parseSize("1kb", result));
	CHECK(!Str::parseSize("1 k", result));
	CHECK(!Str::parseSize("1.5m", result));
	CHECK(!Str::parseSize("-1k", result));
	CHECK(!Str::parseSize("1kk", result));
	CHECK(!Str::parseSize(" 1k", result));
	CHECK_EQ(3UL, result);
}

TEST(str, parse_size_detects_overflow)
{
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();
	unsigned long		result = 5;
	const std::string	overflow = Str::fromUnsigned(maximum) + "g";

	CHECK(!Str::parseSize(overflow, result));
	CHECK_EQ(5UL, result);
}

TEST(str, contains_control_respects_the_tab_option)
{
	CHECK(Str::containsControl(std::string("a\001b")));
	CHECK(Str::containsControl(std::string("a\tb")));
	CHECK(!Str::containsControl(std::string("a\tb"), true));
	CHECK(Str::containsControl(std::string("a\177b")));
	CHECK(!Str::containsControl("plain"));
}

TEST(str, hex_value_decodes_both_cases)
{
	CHECK_EQ(0, Str::hexValue('0'));
	CHECK_EQ(9, Str::hexValue('9'));
	CHECK_EQ(10, Str::hexValue('a'));
	CHECK_EQ(15, Str::hexValue('F'));
	CHECK_EQ(-1, Str::hexValue('g'));
	CHECK_EQ(-1, Str::hexValue('%'));
}

TEST(str, base_name_and_parent_path)
{
	CHECK_EQ(std::string("c.txt"), Str::baseName("a/b/c.txt"));
	CHECK_EQ(std::string("c.txt"), Str::baseName("c.txt"));
	CHECK_EQ(std::string(""), Str::baseName("a/b/"));
	CHECK_EQ(std::string("a/b"), Str::parentPath("a/b/c.txt"));
	CHECK_EQ(std::string("."), Str::parentPath("c.txt"));
	CHECK_EQ(std::string("/"), Str::parentPath("/c.txt"));
}

TEST(str, from_unsigned_round_trip)
{
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();

	CHECK_EQ(std::string("0"), Str::fromUnsigned(0));
	CHECK_EQ(std::string("42"), Str::fromUnsigned(42UL));
	CHECK_EQ(Str::fromUnsigned(maximum), Str::fromUnsigned(maximum));
}

TEST(str, from_unsigned_and_parse_unsigned_round_trip_random)
{
	TestRandom	random(0x5EEDUL);

	for (int step = 0; step < 500; ++step)
	{
		const unsigned long	value = random.next();
		unsigned long		parsed = 0;

		CHECK(Str::parseUnsigned(Str::fromUnsigned(value), parsed));
		CHECK_EQ(value, parsed);
	}
}
