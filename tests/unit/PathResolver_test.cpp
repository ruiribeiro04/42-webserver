#include "test_framework.hpp"
#include "PathResolver.hpp"

#include <string>
#include <vector>

static std::vector<std::string>	one(const std::string &segment)
{
	std::vector<std::string>	result;

	result.push_back(segment);
	return (result);
}

static std::vector<std::string>	two(const std::string &first,
	const std::string &second)
{
	std::vector<std::string>	result;

	result.push_back(first);
	result.push_back(second);
	return (result);
}

TEST(path_resolver, joins_root_and_segments)
{
	std::string	result;

	CHECK(PathResolver::join("/var/www", two("assets", "site.css"), result));
	CHECK_EQ(std::string("/var/www/assets/site.css"), result);
}

TEST(path_resolver, normalises_root_slashes)
{
	std::string	result;

	CHECK(PathResolver::join("/var/www/", one("a"), result));
	CHECK_EQ(std::string("/var/www/a"), result);
	CHECK(PathResolver::join("/var/www///", one("a"), result));
	CHECK_EQ(std::string("/var/www/a"), result);
	CHECK(PathResolver::join("www/", one("a"), result));
	CHECK_EQ(std::string("www/a"), result);
}

TEST(path_resolver, root_alone_is_valid)
{
	std::string	result;

	CHECK(PathResolver::join("/var/www/", std::vector<std::string>(),
		result));
	CHECK_EQ(std::string("/var/www"), result);
	CHECK(PathResolver::join("/", std::vector<std::string>(), result));
	CHECK_EQ(std::string("/"), result);
}

TEST(path_resolver, joins_under_the_filesystem_root)
{
	std::string	result;

	CHECK(PathResolver::join("/", two("etc", "hosts"), result));
	CHECK_EQ(std::string("/etc/hosts"), result);
}

TEST(path_resolver, rejects_unsafe_segments)
{
	std::string	result("untouched");

	CHECK(!PathResolver::join("/var/www", one(".."), result));
	CHECK(!PathResolver::join("/var/www", one("."), result));
	CHECK(!PathResolver::join("/var/www", one(""), result));
	CHECK(!PathResolver::join("/var/www", one("a/b"), result));
	CHECK(!PathResolver::join("/var/www", one(std::string("a\0b", 3)),
		result));
	CHECK(!PathResolver::join("/var/www", one("\x7F"), result));
	CHECK(!PathResolver::join("/var/www", one("line\nbreak"), result));
	CHECK_EQ(std::string("untouched"), result);
}

TEST(path_resolver, dot_sequences_that_are_not_dotdot_are_safe)
{
	std::string	result;

	CHECK(PathResolver::isSafeSegment("..."));
	CHECK(PathResolver::isSafeSegment(".hidden"));
	CHECK(PathResolver::isSafeSegment("..hidden"));
	CHECK(PathResolver::join("/var/www", one("..."), result));
	CHECK_EQ(std::string("/var/www/..."), result);
}

TEST(path_resolver, accepts_utf8_segments)
{
	std::string	result;

	CHECK(PathResolver::join("/var/www", one("\xC3\xA9t\xC3\xA9"), result));
	CHECK_EQ(std::string("/var/www/\xC3\xA9t\xC3\xA9"), result);
}

TEST(path_resolver, rejects_overlong_segments)
{
	std::string	result("untouched");
	std::string	segment(PathResolver::MAX_SEGMENT_LENGTH + 1, 'a');

	CHECK(!PathResolver::join("/var/www", one(segment), result));
	CHECK_EQ(std::string("untouched"), result);

	segment.assign(PathResolver::MAX_SEGMENT_LENGTH, 'b');
	CHECK(PathResolver::join("/var/www", one(segment), result));
}

TEST(path_resolver, enforces_the_path_length_limit)
{
	std::string					result;
	std::vector<std::string>	parts;
	const std::string			segment(PathResolver::MAX_SEGMENT_LENGTH, 'x');

	for (std::size_t index = 0; index < 16; ++index)
	{
		parts.push_back(segment);
	}
	CHECK(PathResolver::join("/", parts, result));
	CHECK(result.size() <= PathResolver::MAX_PATH_LENGTH);

	parts.push_back(segment);
	parts.push_back(segment);
	CHECK(!PathResolver::join("/", parts, result));

	// Exact boundary through the root: "/" + (limit - 1) characters.
	std::string	root("/" + std::string(PathResolver::MAX_PATH_LENGTH - 1, 'r'));

	CHECK(PathResolver::join(root, std::vector<std::string>(), result));
	CHECK_EQ(PathResolver::MAX_PATH_LENGTH, result.size());
	root += "r";
	CHECK(!PathResolver::join(root, std::vector<std::string>(), result));
}

TEST(path_resolver, rejects_unusable_roots)
{
	std::string	result("untouched");

	CHECK(!PathResolver::join("", one("a"), result));
	CHECK(!PathResolver::join(std::string("bad\0root", 8), one("a"), result));
	CHECK(!PathResolver::join("bad\nroot", one("a"), result));
	CHECK_EQ(std::string("untouched"), result);
}

TEST(path_resolver, rejects_roots_longer_than_the_limit)
{
	std::string	result("untouched");
	std::string	root("/" + std::string(PathResolver::MAX_PATH_LENGTH, 'r'));

	CHECK(!PathResolver::join(root, std::vector<std::string>(), result));
	CHECK_EQ(std::string("untouched"), result);
}
