#include "test_framework.hpp"
#include "Directory.hpp"

# include <algorithm>
# include <cstddef>
# include <stdexcept>
# include <string>
# include <vector>

static const char *const	FIXTURES = "tests/fixtures/static/";

static std::vector<std::string>	list(const std::string &path)
{
	Directory					directory;
	std::vector<std::string>	names;
	std::string					name;

	if (!directory.open(path))
	{
		throw std::runtime_error("Directory::open failed");
	}
	while (directory.next(name))
	{
		names.push_back(name);
	}
	std::sort(names.begin(), names.end());
	return (names);
}

TEST(directory, lists_a_fixture_directory)
{
	const std::vector<std::string>	names = list(std::string(FIXTURES)
			+ "listing");

	CHECK_EQ(static_cast<std::size_t>(3), names.size());
	CHECK_EQ(std::string("a&b.txt"), names[0]);
	CHECK_EQ(std::string("a.txt"), names[1]);
	CHECK_EQ(std::string("b b.txt"), names[2]);
}

TEST(directory, dot_entries_are_skipped)
{
	const std::vector<std::string>	names = list(FIXTURES);

	for (std::size_t index = 0; index < names.size(); ++index)
	{
		CHECK(names[index] != ".");
		CHECK(names[index] != "..");
	}
}

TEST(directory, a_missing_directory_does_not_open)
{
	Directory	directory;

	CHECK(!directory.open(std::string(FIXTURES) + "nope"));
	CHECK(!directory.isOpen());
	CHECK(!directory.open(std::string(FIXTURES) + "hello.txt"));
}

TEST(directory, closed_directory_yields_nothing)
{
	Directory	directory;
	std::string	name;

	CHECK(!directory.next(name));
	CHECK(!directory.isOpen());
	CHECK(directory.open(FIXTURES));
	CHECK(directory.isOpen());
	directory.close();
	CHECK(!directory.isOpen());
	CHECK(!directory.next(name));
}
