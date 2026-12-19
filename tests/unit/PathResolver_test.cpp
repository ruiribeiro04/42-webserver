#include "test_framework.hpp"
#include "http/PathResolver.hpp"

#include <string>
#include <vector>

namespace http = webserv::http;

namespace
{

std::vector<std::string>	one(const std::string &segment)
{
	std::vector<std::string>	result;

	result.push_back(segment);
	return result;
}

std::vector<std::string>	two(const std::string &first, const std::string &second)
{
	std::vector<std::string>	result;

	result.push_back(first);
	result.push_back(second);
	return result;
}

} // namespace

TEST(path_resolver, joins_root_and_segments)
{
	std::string	result;

	CHECK(http::PathResolver::join("/var/www", two("assets", "site.css"), result));
	CHECK_EQ(std::string("/var/www/assets/site.css"), result);
}

TEST(path_resolver, normalises_root_slashes)
{
	std::string	result;

	CHECK(http::PathResolver::join("/var/www/", one("a"), result));
	CHECK_EQ(std::string("/var/www/a"), result);
	CHECK(http::PathResolver::join("/var/www///", one("a"), result));
	CHECK_EQ(std::string("/var/www/a"), result);
	CHECK(http::PathResolver::join("www/", one("a"), result));
	CHECK_EQ(std::string("www/a"), result);
}

TEST(path_resolver, root_alone_is_valid)
{
	std::string	result;

	CHECK(http::PathResolver::join("/var/www/", std::vector<std::string>(), result));
	CHECK_EQ(std::string("/var/www"), result);
	CHECK(http::PathResolver::join("/", std::vector<std::string>(), result));
	CHECK_EQ(std::string("/"), result);
}

TEST(path_resolver, joins_under_the_filesystem_root)
{
	std::string	result;

	CHECK(http::PathResolver::join("/", two("etc", "hosts"), result));
	CHECK_EQ(std::string("/etc/hosts"), result);
}

TEST(path_resolver, rejects_unsafe_segments)
{
	std::string	result("untouched");

	CHECK(!http::PathResolver::join("/var/www", one(".."), result));
	CHECK(!http::PathResolver::join("/var/www", one("."), result));
	CHECK(!http::PathResolver::join("/var/www", one(""), result));
	CHECK(!http::PathResolver::join("/var/www", one("a/b"), result));
	CHECK(!http::PathResolver::join("/var/www", one(std::string("a\0b", 3)), result));
	CHECK(!http::PathResolver::join("/var/www", one("\x7F"), result));
	CHECK(!http::PathResolver::join("/var/www", one("line\nbreak"), result));
	CHECK_EQ(std::string("untouched"), result);
}

TEST(path_resolver, dot_sequences_that_are_not_dotdot_are_safe)
{
	std::string	result;

	CHECK(http::PathResolver::isSafeSegment("..."));
	CHECK(http::PathResolver::isSafeSegment(".hidden"));
	CHECK(http::PathResolver::isSafeSegment("..hidden"));
	CHECK(http::PathResolver::join("/var/www", one("..."), result));
	CHECK_EQ(std::string("/var/www/..."), result);
}

TEST(path_resolver, accepts_utf8_segments)
{
	std::string	result;

	CHECK(http::PathResolver::join("/var/www", one("\xC3\xA9t\xC3\xA9"), result));
	CHECK_EQ(std::string("/var/www/\xC3\xA9t\xC3\xA9"), result);
}

TEST(path_resolver, rejects_overlong_segments)
{
	std::string	result("untouched");
	std::string	segment(http::PathResolver::kMaxSegmentLength + 1, 'a');

	CHECK(!http::PathResolver::join("/var/www", one(segment), result));
	CHECK_EQ(std::string("untouched"), result);

	segment.assign(http::PathResolver::kMaxSegmentLength, 'b');
	CHECK(http::PathResolver::join("/var/www", one(segment), result));
}

TEST(path_resolver, enforces_the_path_length_limit)
{
	std::string					result;
	std::vector<std::string>	parts;
	const std::string			segment(http::PathResolver::kMaxSegmentLength, 'x');

	for (std::size_t index = 0; index < 16; ++index)
		parts.push_back(segment);
	CHECK(http::PathResolver::join("/", parts, result));
	CHECK(result.size() <= http::PathResolver::kMaxPathLength);

	parts.push_back(segment);
	parts.push_back(segment);
	CHECK(!http::PathResolver::join("/", parts, result));

	// Exact boundary through the root: "/" + (limit - 1) characters.
	std::string	root("/" + std::string(http::PathResolver::kMaxPathLength - 1, 'r'));

	CHECK(http::PathResolver::join(root, std::vector<std::string>(), result));
	CHECK_EQ(http::PathResolver::kMaxPathLength, result.size());
	root += "r";
	CHECK(!http::PathResolver::join(root, std::vector<std::string>(), result));
}

TEST(path_resolver, rejects_unusable_roots)
{
	std::string	result("untouched");

	CHECK(!http::PathResolver::join("", one("a"), result));
	CHECK(!http::PathResolver::join(std::string("bad\0root", 8), one("a"), result));
	CHECK(!http::PathResolver::join("bad\nroot", one("a"), result));
	CHECK_EQ(std::string("untouched"), result);
}

TEST(path_resolver, rejects_roots_longer_than_the_limit)
{
	std::string	result("untouched");
	std::string	root("/" + std::string(http::PathResolver::kMaxPathLength, 'r'));

	CHECK(!http::PathResolver::join(root, std::vector<std::string>(), result));
	CHECK_EQ(std::string("untouched"), result);
}
