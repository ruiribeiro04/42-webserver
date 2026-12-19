#include "test_framework.hpp"
#include "Query.hpp"
#include "UriError.hpp"

#include <string>

TEST(query, empty_query_has_no_params)
{
	const Query	query("");

	CHECK_EQ(static_cast<std::size_t>(0), query.params().size());
	CHECK(!query.has("a"));
}

TEST(query, parses_simple_pairs)
{
	const Query	query("a=1&b=2");
	std::string	value;

	CHECK_EQ(static_cast<std::size_t>(2), query.params().size());
	CHECK(query.has("a"));
	CHECK(query.get("a", value));
	CHECK_EQ(std::string("1"), value);
	CHECK(query.get("b", value));
	CHECK_EQ(std::string("2"), value);
}

TEST(query, first_occurrence_wins)
{
	const Query	query("a=1&a=2");
	std::string	value;

	CHECK_EQ(static_cast<std::size_t>(2), query.params().size());
	CHECK(query.get("a", value));
	CHECK_EQ(std::string("1"), value);
}

TEST(query, missing_key_leaves_value_untouched)
{
	const Query	query("a=1");
	std::string	value("keep");

	CHECK(!query.has("b"));
	CHECK(!query.get("b", value));
	CHECK_EQ(std::string("keep"), value);
}

TEST(query, handles_keys_without_values)
{
	const Query	query("flag&empty=&a=b");
	std::string	value("x");

	CHECK(query.has("flag"));
	CHECK(query.get("flag", value));
	CHECK_EQ(std::string(""), value);
	CHECK(query.get("empty", value));
	CHECK_EQ(std::string(""), value);
}

TEST(query, splits_only_on_the_first_equals)
{
	const Query	query("token=a=b=c");
	std::string	value;

	CHECK(query.get("token", value));
	CHECK_EQ(std::string("a=b=c"), value);
}

TEST(query, decodes_percent_and_plus)
{
	const Query	query("q=hello+world&path=%2Fa%2Fb&plus=%2B");
	std::string	value;

	CHECK(query.get("q", value));
	CHECK_EQ(std::string("hello world"), value);
	CHECK(query.get("path", value));
	CHECK_EQ(std::string("/a/b"), value);
	CHECK(query.get("plus", value));
	CHECK_EQ(std::string("+"), value);
}

TEST(query, ignores_empty_fields)
{
	const Query	query("&&a=1&&&b=2&");

	CHECK_EQ(static_cast<std::size_t>(2), query.params().size());
	CHECK(query.has("a"));
	CHECK(query.has("b"));
}

TEST(query, keeps_an_empty_key)
{
	const Query	query("=value");
	std::string	value;

	CHECK_EQ(static_cast<std::size_t>(1), query.params().size());
	CHECK(query.get("", value));
	CHECK_EQ(std::string("value"), value);
}

TEST(query, rejects_malformed_encoding)
{
	CHECK_THROWS(Query("a=%"), UriError);
	CHECK_THROWS(Query("a=%4"), UriError);
	CHECK_THROWS(Query("a=%GG"), UriError);
}

TEST(query, rejects_control_characters)
{
	CHECK_THROWS(Query("a=%00"), UriError);
	CHECK_THROWS(Query("a=%0A"), UriError);
	CHECK_THROWS(Query("%7F=v"), UriError);
}
