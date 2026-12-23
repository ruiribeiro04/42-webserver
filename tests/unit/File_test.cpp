#include "test_framework.hpp"
#include "File.hpp"
#include "support/TempDir.hpp"

# include <cstddef>
# include <string>

# include <unistd.h>

static const char *const	FIXTURES = "tests/fixtures/static/";

static std::string	readAll(const std::string &path)
{
	File	file;

	if (file.openRead(path) != File::OPENED)
	{
		return ("");
	}
	char		buffer[256];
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
	return (contents);
}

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
	CHECK(file.modified() > 0);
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

TEST(file, creates_writes_and_reads_a_new_file)
{
	TempDir		directory;
	const std::string	path = directory.child("new.txt");
	File		file;

	CHECK_EQ(File::OPENED, file.create(path));
	CHECK(file.isOpen());
	file.write("hello", 5);
	CHECK_EQ(static_cast<std::size_t>(5), file.size());
	file.close();
	CHECK_EQ(std::string("hello"), readAll(path));
}

TEST(file, create_never_overwrites)
{
	TempDir		directory;
	const std::string	path = directory.child("once.txt");
	File		file;

	CHECK_EQ(File::OPENED, file.create(path));
	file.write("first");
	file.close();
	File	again;

	CHECK_EQ(File::EXISTS, again.create(path));
	CHECK_EQ(std::string("first"), readAll(path));
}

TEST(file, create_reports_a_missing_parent)
{
	TempDir		directory;
	File		file;

	CHECK_EQ(File::MISSING, file.create(directory.child("nope/file")));
}

TEST(file, create_reports_an_existing_directory)
{
	TempDir		directory;
	File		file;

	CHECK(directory.makeDirectory("sub"));
	CHECK_EQ(File::EXISTS, file.create(directory.child("sub")));
}

TEST(file, containment_rejects_a_symlinked_intermediate_directory)
{
	TempDir		directory;
	const std::string	jail = directory.child("jail");
	const std::string	real = directory.child("real");

	CHECK(directory.makeDirectory("jail"));
	CHECK(directory.makeDirectory("real"));
	CHECK(::symlink(real.c_str(), directory.child("jail/link").c_str())
		== 0);
	CHECK(File::isContained(jail, jail + "/real/file.txt"));
	CHECK(File::isContained(jail, jail + "/missing/file.txt"));
	CHECK(!File::isContained(jail, jail + "/link/file.txt"));
	CHECK(!File::isContained(jail, jail + "/../outside.txt"));
	CHECK(!File::isContained(jail, jail + "x/file.txt"));
	CHECK(File::isContained(jail, jail));
}

TEST(file, erase_removes_only_regular_files)
{
	TempDir		directory;
	const std::string	path = directory.child("gone.txt");
	File		file;

	CHECK_EQ(File::OPENED, file.create(path));
	file.close();
	CHECK(File::erase(path));
	CHECK_EQ(File::MISSING, file.openRead(path));

	CHECK(directory.makeDirectory("sub"));
	CHECK(!File::erase(directory.child("sub")));
	CHECK(!File::erase(directory.child("not-there")));
	CHECK(!File::erase("/"));
}
