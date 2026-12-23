#include "test_framework.hpp"
#include "File.hpp"

# include <cstddef>
# include <string>

static const char *const	FIXTURES = "tests/fixtures/static/";

TEST(file, default_is_closed)
{
	const File	file;

	CHECK(!file.isOpen());
	CHECK_EQ(-1, file.fd());
	CHECK_EQ(static_cast<std::size_t>(0), file.size());
}

TEST(file, opens_a_regular_file_and_reports_its_size)
{
	File	file;

	CHECK_EQ(File::OPENED, file.openRead(std::string(FIXTURES) + "hello.txt"));
	CHECK(file.isOpen());
	CHECK(file.fd() >= 0);
	CHECK_EQ(static_cast<std::size_t>(14), file.size());
}

TEST(file, reads_the_whole_file_in_chunks)
{
	File	file;

	CHECK_EQ(File::OPENED, file.openRead(std::string(FIXTURES) + "hello.txt"));
	char		buffer[5];
	std::string	contents;

	for (;;)
	{
		const std::size_t	count = file.read(buffer, sizeof(buffer));

		if (count == 0)
		{
			break;
		}
		contents.append(buffer, count);
	}
	CHECK_EQ(std::string("hello fixture\n"), contents);
	CHECK_EQ(static_cast<std::size_t>(0), file.read(buffer, sizeof(buffer)));
}

TEST(file, a_missing_file_is_reported_as_missing)
{
	File	file;

	CHECK_EQ(File::MISSING,
		file.openRead(std::string(FIXTURES) + "does-not-exist"));
	CHECK(!file.isOpen());
}

TEST(file, a_directory_is_reported_as_a_directory)
{
	File	file;

	CHECK_EQ(File::DIRECTORY, file.openRead(FIXTURES));
	CHECK(!file.isOpen());
}

TEST(file, symlinks_are_denied)
{
	File	file;

	CHECK_EQ(File::DENIED, file.openRead(std::string(FIXTURES)
			+ "link-out"));
	CHECK(!file.isOpen());
}

TEST(file, opening_again_closes_the_previous_descriptor)
{
	File	file;

	CHECK_EQ(File::OPENED, file.openRead(std::string(FIXTURES) + "hello.txt"));
	CHECK_EQ(static_cast<std::size_t>(14), file.size());
	CHECK_EQ(File::OPENED, file.openRead(std::string(FIXTURES) + "index.html"));
	CHECK_EQ(static_cast<std::size_t>(149), file.size());
	file.close();
	CHECK(!file.isOpen());
}

TEST(file, swap_exchanges_the_payload)
{
	File	first;
	File	second;

	CHECK_EQ(File::OPENED,
		first.openRead(std::string(FIXTURES) + "hello.txt"));
	second.swap(first);
	CHECK(!first.isOpen());
	CHECK(second.isOpen());
	CHECK_EQ(static_cast<std::size_t>(14), second.size());
	second.close();
}

TEST(file, reading_a_closed_file_returns_zero)
{
	File	file;
	char	buffer[4];

	CHECK_EQ(static_cast<std::size_t>(0), file.read(buffer, sizeof(buffer)));
}
