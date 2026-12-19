#include "test_framework.hpp"
#include "PathResolver.hpp"
#include "Uri.hpp"
#include "UriError.hpp"
#include "support/TestRandom.hpp"

#include <string>
#include <vector>

TEST(uri, root_target)
{
	const Uri	uri("/");

	CHECK_EQ(std::string("/"), uri.path());
	CHECK_EQ(static_cast<std::size_t>(0), uri.segments().size());
	CHECK(uri.endsWithSlash());
	CHECK(!uri.hasQuery());
	CHECK_EQ(std::string(""), uri.query());
}

TEST(uri, plain_and_nested_paths)
{
	Uri	uri("/index.html");

	CHECK_EQ(std::string("/index.html"), uri.path());
	CHECK(!uri.endsWithSlash());
	CHECK_EQ(static_cast<std::size_t>(1), uri.segments().size());
	CHECK_EQ(std::string("index.html"), uri.segments()[0]);

	const Uri	nested("/assets/css/site.css");

	CHECK_EQ(std::string("/assets/css/site.css"), nested.path());
	CHECK_EQ(static_cast<std::size_t>(3), nested.segments().size());
}

TEST(uri, keeps_the_trailing_slash)
{
	const Uri	uri("/directory/sub/");

	CHECK_EQ(std::string("/directory/sub/"), uri.path());
	CHECK(uri.endsWithSlash());
	CHECK_EQ(static_cast<std::size_t>(2), uri.segments().size());
}

TEST(uri, collapses_empty_and_dot_segments)
{
	CHECK_EQ(std::string("/a/b"), Uri("//a//./b").path());
	CHECK_EQ(std::string("/a/b"), Uri("/a/./b").path());
	CHECK_EQ(std::string("/b"), Uri("/%2e/b").path());
	CHECK_EQ(std::string("/"), Uri("///").path());
}

TEST(uri, rejects_parent_segments)
{
	CHECK_THROWS(Uri("/.."), UriError);
	CHECK_THROWS(Uri("/a/../b"), UriError);
	CHECK_THROWS(Uri("/%2e%2e"), UriError);
	CHECK_THROWS(Uri("/%2E%2E/x"), UriError);
	CHECK_THROWS(Uri("/a/%2e%2e%2fb"), UriError);
}

TEST(uri, rejects_encoded_slashes_inside_segments)
{
	CHECK_THROWS(Uri("/a%2fb"), UriError);
	CHECK_THROWS(Uri("/%2F"), UriError);
}

TEST(uri, decodes_without_treating_plus_as_space)
{
	CHECK_EQ(std::string("/a b"), Uri("/a%20b").path());
	CHECK_EQ(std::string("/a+b"), Uri("/a+b").path());
	CHECK_EQ(std::string("/\xC3\xA9"), Uri("/%C3%A9").path());
}

TEST(uri, rejects_non_origin_form_targets)
{
	CHECK_THROWS(Uri(""), UriError);
	CHECK_THROWS(Uri("index.html"), UriError);
	CHECK_THROWS(Uri("http://example.com/"), UriError);
	CHECK_THROWS(Uri("*"), UriError);
}

TEST(uri, rejects_control_characters)
{
	CHECK_THROWS(Uri("/a%00b"), UriError);
	CHECK_THROWS(Uri("/a%1Fb"), UriError);
	CHECK_THROWS(Uri("/a%7Fb"), UriError);
	CHECK_THROWS(Uri("/a\nb"), UriError);
}

TEST(uri, splits_the_query_string)
{
	const Uri	uri("/search?q=cats&page=2");

	CHECK_EQ(std::string("/search"), uri.path());
	CHECK(uri.hasQuery());
	CHECK_EQ(std::string("q=cats&page=2"), uri.query());
	CHECK(!uri.endsWithSlash());

	const Uri	empty("/path?");

	CHECK(empty.hasQuery());
	CHECK_EQ(std::string(""), empty.query());

	const Uri	questionMarkInValue("/path?next=/a?b=1");

	CHECK_EQ(std::string("next=/a?b=1"), questionMarkInValue.query());
}

TEST(uri, handles_long_paths)
{
	const std::string	segment(4096, 'a');
	const std::string	target = "/" + segment;
	const Uri			uri(target);

	CHECK_EQ(static_cast<std::size_t>(1), uri.segments().size());
	CHECK_EQ(segment, uri.segments()[0]);
}

TEST(uri, random_safe_segments_survive_uri_and_path_resolver)
{
	TestRandom					random(0xC0DEUL);
	const std::string			alphabet("abcdefghijklmnopqrstuvwxyz0123456789-_~");
	std::vector<std::string>	segments;

	for (int step = 0; step < 100; ++step)
	{
		const std::size_t	length = random.below(12) + 1;
		std::string			segment;

		for (std::size_t index = 0; index < length; ++index)
		{
			segment.push_back(alphabet[random.below(alphabet.size())]);
		}
		const Uri	uri("/" + segment);

		CHECK_EQ(segment, uri.segments()[0]);
		CHECK(PathResolver::isSafeSegment(segment));
		segments.push_back(segment);
	}

	std::string	path;

	CHECK(PathResolver::join("/base", segments, path));
	CHECK(path.size() > std::string("/base").size());
}
