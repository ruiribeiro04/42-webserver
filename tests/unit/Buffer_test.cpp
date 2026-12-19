#include "test_framework.hpp"
#include "support/Random.hpp"
#include "util/Buffer.hpp"

#include <cstddef>
#include <string>

namespace util = webserv::util;

TEST(buffer, starts_empty)
{
	const util::Buffer	buffer;

	CHECK(buffer.empty());
	CHECK_EQ(static_cast<std::size_t>(0), buffer.size());
	CHECK(buffer.data() == NULL);
	CHECK_EQ(std::string(""), buffer.toString());
}

TEST(buffer, appends_strings_bytes_and_pointers)
{
	util::Buffer	buffer;

	buffer.append("hel");
	buffer.append(std::string("lo"));
	buffer.append('!');
	CHECK_EQ(static_cast<std::size_t>(6), buffer.size());
	CHECK_EQ(std::string("hello!"), buffer.toString());
	CHECK(buffer.data() != NULL);
	CHECK_EQ('h', *buffer.data());
}

TEST(buffer, consume_removes_from_the_front)
{
	util::Buffer	buffer;

	buffer.append("abcdef");
	CHECK(buffer.consume(2));
	CHECK_EQ(std::string("cdef"), buffer.toString());
	CHECK_EQ(static_cast<std::size_t>(4), buffer.size());
	CHECK(buffer.consume(4));
	CHECK(buffer.empty());
	CHECK_EQ(std::string(""), buffer.toString());
}

TEST(buffer, consume_beyond_size_changes_nothing)
{
	util::Buffer	buffer;

	buffer.append("abc");
	CHECK(!buffer.consume(4));
	CHECK_EQ(std::string("abc"), buffer.toString());
	CHECK_EQ(static_cast<std::size_t>(3), buffer.size());
}

TEST(buffer, clear_empties_the_buffer)
{
	util::Buffer	buffer;

	buffer.append("payload");
	buffer.consume(2);
	buffer.clear();
	CHECK(buffer.empty());
	CHECK_EQ(std::string(""), buffer.toString());
}

TEST(buffer, handles_binary_data_and_nul_bytes)
{
	util::Buffer	buffer;
	const char		bytes[4] = {'\0', 'a', '\0', 'b'};
	std::size_t		position = 99;

	buffer.append(bytes, 4);
	CHECK_EQ(static_cast<std::size_t>(4), buffer.size());
	CHECK(buffer.find(std::string("\0a\0", 3), 0, position));
	CHECK_EQ(static_cast<std::size_t>(0), position);
	CHECK(buffer.find(std::string("b"), 0, position));
	CHECK_EQ(static_cast<std::size_t>(3), position);
}

TEST(buffer, finds_delimiter_split_across_appends)
{
	util::Buffer	buffer;
	std::size_t		position = 0;

	buffer.append("GET / HTTP/1.1\r");
	CHECK(!buffer.find("\r\n\r\n", 0, position));
	buffer.append("\n\r\n");
	CHECK(buffer.find("\r\n\r\n", 0, position));
	CHECK_EQ(static_cast<std::size_t>(14), position);
}

TEST(buffer, find_respects_the_start_offset)
{
	util::Buffer	buffer;
	std::size_t		position = 0;

	buffer.append("aaaa");
	CHECK(buffer.find("aa", 0, position));
	CHECK_EQ(static_cast<std::size_t>(0), position);
	CHECK(buffer.find("aa", 1, position));
	CHECK_EQ(static_cast<std::size_t>(1), position);
	CHECK(!buffer.find("aa", 3, position));
	CHECK(!buffer.find("aa", 4, position));
	CHECK(!buffer.find("aa", 5, position));
}

TEST(buffer, empty_needle_never_matches)
{
	util::Buffer	buffer;
	std::size_t		position = 0;

	buffer.append("abc");
	CHECK(!buffer.find("", 0, position));
}

TEST(buffer, copy_and_assignment_are_independent)
{
	util::Buffer	original;

	original.append("shared");
	const util::Buffer	copied(original);
	util::Buffer		assigned;

	assigned = original;
	original.consume(3);
	CHECK_EQ(std::string("shared"), copied.toString());
	CHECK_EQ(std::string("shared"), assigned.toString());
	CHECK_EQ(std::string("red"), original.toString());
}

TEST(buffer, compacts_without_losing_data)
{
	util::Buffer	buffer(8);

	buffer.append("abcdefghij");
	CHECK(buffer.consume(9));
	CHECK_EQ(std::string("j"), buffer.toString());
}

TEST(buffer, survives_thousands_of_compact_cycles)
{
	util::Buffer	buffer(16);
	bool			consumed = true;

	for (int cycle = 0; cycle < 20000; ++cycle)
	{
		buffer.append(std::string("0123456789"));
		consumed = buffer.consume(10) && consumed;
	}
	CHECK(consumed);
	CHECK(buffer.empty());
}

TEST(buffer, matches_a_reference_model)
{
	util::Buffer	buffer(32);
	std::string		reference;
	testfw::Random	random(0xC0FFEEUL);

	for (int step = 0; step < 2000; ++step)
	{
		const unsigned long	choice = random.below(3);

		if (choice == 0)
		{
			const std::size_t	length = random.below(40);
			std::string			chunk;

			for (std::size_t index = 0; index < length; ++index)
				chunk.push_back(static_cast<char>(random.below(256)));
			if (random.below(2) == 0)
			{
				buffer.append(chunk);
			}
			else
			{
				buffer.append(chunk.data(), chunk.size());
			}
			reference += chunk;
		}
		else if (choice == 1)
		{
			const std::size_t	length = random.below(reference.size() + 3);
			const bool			expected = length <= reference.size();

			CHECK_EQ(expected, buffer.consume(length));
			if (expected)
				reference.erase(0, length);
		}
		else
		{
			std::size_t	needle_length = random.below(3);
			std::string	needle;

			for (std::size_t index = 0; index < needle_length; ++index)
				needle.push_back(static_cast<char>('a' + random.below(4)));
			const std::size_t	from = random.below(reference.size() + 2);
			const std::size_t	expected = reference.find(needle, from);
			std::size_t			position = 0;
			const bool			found = needle.empty() || from > reference.size()
				? false : expected != std::string::npos;

			CHECK_EQ(found, buffer.find(needle, from, position));
			if (found)
				CHECK_EQ(expected, position);
		}
		CHECK_EQ(reference, buffer.toString());
	}
}
