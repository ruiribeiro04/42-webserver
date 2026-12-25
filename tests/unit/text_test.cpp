#include "test_helpers.hpp"

#include "http/MimeType.hpp"
#include "http/Pages.hpp"
#include "http/Url.hpp"
#include "utils/FileSystem.hpp"
#include "utils/Text.hpp"

#include <limits>

TEST(text, trim_removes_both_ends_only)
{
	CHECK_EQ(trim("  a b\t\r\n"), "a b");
	CHECK_EQ(trim(" \t "), "");
	CHECK_EQ(trim(""), "");
}

TEST(text, parse_number_is_strict)
{
	unsigned long value = 7;

	CHECK(!parseNumber("", 10, value));
	CHECK(!parseNumber("-1", 10, value));
	CHECK(!parseNumber("+1", 10, value));
	CHECK(!parseNumber(" 1", 10, value));
	CHECK(!parseNumber("1a", 10, value));
	CHECK(!parseNumber("g", 16, value));
	CHECK_EQ(value, 7UL);
	CHECK(parseNumber("0042", 10, value));
	CHECK_EQ(value, 42UL);
	CHECK(parseNumber("fF", 16, value));
	CHECK_EQ(value, 255UL);
}

TEST(text, parse_number_detects_overflow)
{
	const unsigned long maximum = std::numeric_limits<unsigned long>::max();
	unsigned long value = 0;

	CHECK(parseNumber(toString(maximum), 10, value));
	CHECK_EQ(value, maximum);
	CHECK(!parseNumber(toString(maximum) + "0", 10, value));
	CHECK(!parseNumber("fffffffffffffffff", 16, value));
}

TEST(text, finds_control_characters)
{
	CHECK(hasControlCharacter(std::string("a\0b", 3)));
	CHECK(hasControlCharacter("a\nb"));
	CHECK(hasControlCharacter("\x7f"));
	CHECK(!hasControlCharacter("tab\tand \xc3\xa9"));
}

TEST(files, splits_and_joins_paths)
{
	CHECK_EQ(joinPath("www", "a"), "www/a");
	CHECK_EQ(joinPath("www/", "/a"), "www/a");
	CHECK_EQ(joinPath("www", "/a/"), "www/a/");
	CHECK_EQ(joinPath("www", ""), "www");
	CHECK_EQ(directoryOf("www/cgi/a.py"), "www/cgi");
	CHECK_EQ(directoryOf("a.py"), ".");
	CHECK_EQ(directoryOf("/a.py"), "/");
	CHECK_EQ(fileNameOf("www/cgi/a.py"), "a.py");
	CHECK_EQ(fileNameOf("a.py"), "a.py");
}

TEST(files, extension_is_the_last_one_in_lower_case)
{
	CHECK_EQ(extensionOf("a/b.tar.GZ"), ".gz");
	CHECK_EQ(extensionOf("a.d/b"), "");
	CHECK_EQ(extensionOf("a/.hidden"), "");
}

TEST(mime, uses_the_extension)
{
	CHECK_EQ(mimeType("www/A.HTML"), "text/html");
	CHECK_EQ(mimeType("x.png"), "image/png");
	CHECK_EQ(mimeType("x.unknown"), "application/octet-stream");
	CHECK_EQ(mimeType("html"), "application/octet-stream");
}

TEST(url, decodes_escapes)
{
	CHECK_EQ(percentDecode("/a%20b%2Fc+d"), "/a b/c+d");
	CHECK_STATUS(percentDecode("%"), 400);
	CHECK_STATUS(percentDecode("%4"), 400);
	CHECK_STATUS(percentDecode("%zz"), 400);
}

TEST(url, encoding_is_reversible)
{
	std::string everything;

	for (int byte = 1; byte < 256; ++byte)
		everything += static_cast<char>(byte);
	CHECK_EQ(percentEncode("a b&?.txt"), "a%20b%26%3F.txt");
	CHECK_EQ(percentDecode(percentEncode(everything)), everything);
}

TEST(url, normalizes_segments)
{
	CHECK_EQ(normalizePath("/"), "/");
	CHECK_EQ(normalizePath("//a///b/./c"), "/a/b/c");
	CHECK_EQ(normalizePath("/a/"), "/a/");
	CHECK_EQ(normalizePath("/..a/b.."), "/..a/b..");
}

TEST(url, refuses_to_go_up)
{
	CHECK_STATUS(normalizePath("/.."), 400);
	CHECK_STATUS(normalizePath("/a/../b"), 400);
}

TEST(pages, escapes_html)
{
	CHECK_EQ(escapeHtml("<a href=\"x\">'&'</a>"),
		"&lt;a href=&quot;x&quot;&gt;&#39;&amp;&#39;&lt;/a&gt;");
}
