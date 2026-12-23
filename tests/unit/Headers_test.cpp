#include "test_framework.hpp"
#include "Error.hpp"
#include "Headers.hpp"

# include <cstddef>
# include <string>

TEST(headers, starts_empty)
{
	const Headers	headers;

	CHECK(headers.empty());
	CHECK_EQ(static_cast<std::size_t>(0), headers.size());
	CHECK_EQ(static_cast<std::size_t>(0), headers.fields().size());
	CHECK(!headers.has("Host"));
}

TEST(headers, keeps_insertion_order)
{
	Headers	headers;

	headers.add("Host", "example.com");
	headers.add("Accept", "text/html");
	headers.add("Connection", "close");
	CHECK_EQ(static_cast<std::size_t>(3), headers.size());
	CHECK_EQ(std::string("Host"), headers.nameAt(0));
	CHECK_EQ(std::string("example.com"), headers.valueAt(0));
	CHECK_EQ(std::string("Accept"), headers.nameAt(1));
	CHECK_EQ(std::string("Connection"), headers.nameAt(2));
}

TEST(headers, lookup_is_case_insensitive)
{
	Headers	headers;
	std::string	value;

	headers.add("Content-Length", "42");
	CHECK(headers.has("content-length"));
	CHECK(headers.has("CONTENT-LENGTH"));
	CHECK(headers.get("Content-Length", value));
	CHECK_EQ(std::string("42"), value);
	CHECK_EQ(static_cast<std::size_t>(1), headers.count("CONTENT-length"));
	CHECK(!headers.has("Content-Type"));
}

TEST(headers, a_missing_field_leaves_the_output_untouched)
{
	Headers	headers;
	std::string	value("unchanged");

	headers.add("Host", "example.com");
	CHECK(!headers.get("Accept", value));
	CHECK_EQ(std::string("unchanged"), value);
}

TEST(headers, duplicates_are_kept_and_counted)
{
	Headers	headers;
	std::string	value;

	headers.add("X-Tag", "one");
	headers.add("X-Tag", "two");
	headers.add("host", "example.com");
	CHECK_EQ(static_cast<std::size_t>(2), headers.count("x-tag"));
	CHECK_EQ(static_cast<std::size_t>(3), headers.size());
	CHECK(headers.get("X-TAG", value));
	CHECK_EQ(std::string("one"), value);
}

TEST(headers, field_values_are_exposed_by_index)
{
	Headers	headers;

	headers.add("A", "1");
	headers.add("B", "");
	CHECK_EQ(std::string(""), headers.valueAt(1));
	CHECK_THROWS(headers.nameAt(2), Error);
	CHECK_THROWS(headers.valueAt(2), Error);
}

TEST(headers, empty_names_and_values_are_stored_verbatim)
{
	Headers	headers;

	headers.add("", "");
	CHECK_EQ(static_cast<std::size_t>(1), headers.size());
	CHECK(headers.has(""));
	CHECK_EQ(std::string(""), headers.nameAt(0));
}

TEST(headers, copies_are_independent)
{
	Headers	original;

	original.add("Host", "one");
	Headers	copy(original);

	copy.add("Host", "two");
	CHECK_EQ(static_cast<std::size_t>(1), original.size());
	CHECK_EQ(static_cast<std::size_t>(2), copy.size());

	Headers	assigned;

	assigned = original;
	CHECK_EQ(static_cast<std::size_t>(1), assigned.size());
	CHECK_EQ(std::string("Host"), assigned.nameAt(0));
}

TEST(headers, binary_values_survive_copies)
{
	Headers	headers;
	std::string	value("a\0b", 3);

	headers.add("X-Binary", value);
	Headers	copy(headers);

	CHECK_EQ(static_cast<std::size_t>(3), copy.valueAt(0).size());
	CHECK_EQ(value, copy.valueAt(0));
}
