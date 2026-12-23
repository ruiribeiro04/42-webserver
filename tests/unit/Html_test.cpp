#include "test_framework.hpp"
#include "Html.hpp"

# include <string>

TEST(html, plain_text_is_untouched)
{
	CHECK_EQ(std::string("hello world.txt"), Html::escape("hello world.txt"));
	CHECK_EQ(std::string(""), Html::escape(""));
}

TEST(html, escapes_the_five_markup_characters)
{
	CHECK_EQ(std::string("&amp;"), Html::escape("&"));
	CHECK_EQ(std::string("&lt;"), Html::escape("<"));
	CHECK_EQ(std::string("&gt;"), Html::escape(">"));
	CHECK_EQ(std::string("&quot;"), Html::escape("\""));
	CHECK_EQ(std::string("&#39;"), Html::escape("'"));
}

TEST(html, escapes_a_full_string_in_order)
{
	CHECK_EQ(std::string("&lt;a href=&quot;x&amp;y&quot;&gt;"),
		Html::escape("<a href=\"x&y\">"));
}

TEST(html, keeps_utf8_bytes)
{
	CHECK_EQ(std::string("caf\xc3\xa9.txt"), Html::escape("caf\xc3\xa9.txt"));
}
