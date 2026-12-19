#include "test_framework.hpp"
#include "http/Uri.hpp"
#include "http/UriError.hpp"

#include <string>
#include <vector>

namespace http = webserv::http;

TEST(uri, root_target)
{
	const http::Uri	uri("/");

	CHECK_EQ(std::string("/"), uri.path());
	CHECK_EQ(static_cast<std::size_t>(0), uri.segments().size());
	CHECK(uri.endsWithSlash());
	CHECK(!uri.hasQuery());
	CHECK_EQ(std::string(""), uri.query());
}

TEST(uri, plain_and_nested_paths)
{
	http::Uri	uri("/index.html");

	CHECK_EQ(std::string("/index.html"), uri.path());
	CHECK(!uri.endsWithSlash());
	CHECK_EQ(static_cast<std::size_t>(1), uri.segments().size());
	CHECK_EQ(std::string("index.html"), uri.segments()[0]);

	const http::Uri	nested("/assets/css/site.css");
	CHECK_EQ(std::string("/assets/css/site.css"), nested.path());
	CHECK_EQ(static_cast<std::size_t>(3), nested.segments().size());
}

TEST(uri, keeps_the_trailing_slash)
{
	const http::Uri	uri("/directory/sub/");

	CHECK_EQ(std::string("/directory/sub/"), uri.path());
	CHECK(uri.endsWithSlash());
	CHECK_EQ(static_cast<std::size_t>(2), uri.segments().size());
}

TEST(uri, collapses_empty_and_dot_segments)
{
	CHECK_EQ(std::string("/a/b"), http::Uri("//a//./b").path());
	CHECK_EQ(std::string("/a/b"), http::Uri("/a/./b").path());
	CHECK_EQ(std::string("/b"), http::Uri("/%2e/b").path());
	CHECK_EQ(std::string("/"), http::Uri("///").path());
}

TEST(uri, rejects_parent_segments)
{
	CHECK_THROWS(http::Uri("/.."), http::UriError);
	CHECK_THROWS(http::Uri("/a/../b"), http::UriError);
	CHECK_THROWS(http::Uri("/%2e%2e"), http::UriError);
	CHECK_THROWS(http::Uri("/%2E%2E/x"), http::UriError);
	CHECK_THROWS(http::Uri("/a/%2e%2e%2fb"), http::UriError);
}

TEST(uri, rejects_encoded_slashes_inside_segments)
{
	CHECK_THROWS(http::Uri("/a%2fb"), http::UriError);
	CHECK_THROWS(http::Uri("/%2F"), http::UriError);
}

TEST(uri, decodes_without_treating_plus_as_space)
{
	CHECK_EQ(std::string("/a b"), http::Uri("/a%20b").path());
	CHECK_EQ(std::string("/a+b"), http::Uri("/a+b").path());
	CHECK_EQ(std::string("/\xC3\xA9"), http::Uri("/%C3%A9").path());
}

TEST(uri, rejects_non_origin_form_targets)
{
	CHECK_THROWS(http::Uri(""), http::UriError);
	CHECK_THROWS(http::Uri("index.html"), http::UriError);
	CHECK_THROWS(http::Uri("http://example.com/"), http::UriError);
	CHECK_THROWS(http::Uri("*"), http::UriError);
}

TEST(uri, rejects_control_characters)
{
	CHECK_THROWS(http::Uri("/a%00b"), http::UriError);
	CHECK_THROWS(http::Uri("/a%1Fb"), http::UriError);
	CHECK_THROWS(http::Uri("/a%7Fb"), http::UriError);
	CHECK_THROWS(http::Uri("/a\nb"), http::UriError);
}

TEST(uri, splits_the_query_string)
{
	const http::Uri	uri("/search?q=cats&page=2");

	CHECK_EQ(std::string("/search"), uri.path());
	CHECK(uri.hasQuery());
	CHECK_EQ(std::string("q=cats&page=2"), uri.query());
	CHECK(!uri.endsWithSlash());

	const http::Uri	empty("/path?");
	CHECK(empty.hasQuery());
	CHECK_EQ(std::string(""), empty.query());

	const http::Uri	question_mark_in_value("/path?next=/a?b=1");
	CHECK_EQ(std::string("next=/a?b=1"), question_mark_in_value.query());
}

TEST(uri, handles_long_paths)
{
	const std::string	segment(4096, 'a');
	const std::string	target = "/" + segment;
	const http::Uri		uri(target);

	CHECK_EQ(static_cast<std::size_t>(1), uri.segments().size());
	CHECK_EQ(segment, uri.segments()[0]);
}
