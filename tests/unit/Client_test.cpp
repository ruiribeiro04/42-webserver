#include "test_framework.hpp"
#include "Client.hpp"
#include "File.hpp"
#include "RequestParser.hpp"
#include "support/TestSocket.hpp"

# include <cstddef>
# include <string>

# include <signal.h>

TEST(client, default_is_closed)
{
	const Client	client;

	CHECK(!client.isOpen());
	CHECK_EQ(-1, client.fd());
	CHECK_EQ(Client::CLOSED, client.state());
	CHECK(client.server() == NULL);
}

TEST(client, open_starts_the_header_deadline)
{
	TestSocketPair	pair;
	Client			client;
	const std::size_t	now = 1000;

	client.open(pair.first(), NULL, "127.0.0.1:5555", now);
	CHECK(client.isOpen());
	CHECK(!pair.first().valid());
	CHECK_EQ(Client::READING_REQUEST, client.state());
	CHECK_EQ(now + Client::HEAD_TIMEOUT_MS, client.deadline());
	CHECK(!client.timedOut(now + Client::HEAD_TIMEOUT_MS - 1));
	CHECK(client.timedOut(now + Client::HEAD_TIMEOUT_MS));
	CHECK_EQ(std::string("127.0.0.1:5555"), client.peer());
	CHECK(client.server() == NULL);
}

TEST(client, reads_available_bytes_and_detects_eof)
{
	TestSocketPair	pair;
	Client			client;

	client.open(pair.first(), NULL, "peer", 0);
	sendAll(pair.second().get(), "GET / HTTP/1.1\r\n");
	CHECK(client.readSocket());
	CHECK_EQ(std::string("GET / HTTP/1.1\r\n"), client.input().toString());
	sendAll(pair.second().get(), "tail");
	CHECK(client.readSocket());
	CHECK_EQ(std::string("GET / HTTP/1.1\r\ntail"), client.input().toString());
	pair.second().close();
	CHECK(!client.readSocket());
}

TEST(client, flush_writes_the_output_buffer)
{
	TestSocketPair	pair;
	Client			client;
	char			buffer[8];

	client.open(pair.first(), NULL, "peer", 0);
	client.output().append("hello");
	CHECK_EQ(static_cast<std::size_t>(5), client.flush());
	CHECK(client.output().empty());
	CHECK_EQ(static_cast<ssize_t>(5), ::read(pair.second().get(), buffer, 5));
	CHECK_EQ(std::string("hello"), std::string(buffer, 5));
	CHECK_EQ(static_cast<std::size_t>(0), client.flush());
}

TEST(client, flush_marks_a_fatal_write_error)
{
	TestSocketPair	pair;
	Client			client;

	client.open(pair.first(), NULL, "peer", 0);
	client.output().append("hello");
	pair.second().close();
	::signal(SIGPIPE, SIG_IGN);
	CHECK_EQ(static_cast<std::size_t>(0), client.flush());
	::signal(SIGPIPE, SIG_DFL);
	CHECK(client.writeFailed());
	CHECK(client.output().empty());
	client.close();
	CHECK(!client.writeFailed());
}

TEST(client, every_state_has_its_own_deadline)
{
	TestSocketPair	pair;
	Client			client;

	client.open(pair.first(), NULL, "peer", 100);
	client.setState(Client::READING_BODY, 300);
	CHECK_EQ(static_cast<std::size_t>(300) + Client::BODY_TIMEOUT_MS,
		client.deadline());
	client.setState(Client::WRITING, 500);
	CHECK_EQ(static_cast<std::size_t>(500) + Client::WRITE_TIMEOUT_MS,
		client.deadline());
	client.setState(Client::CLOSING, 900);
	CHECK_EQ(static_cast<std::size_t>(900) + Client::WRITE_TIMEOUT_MS,
		client.deadline());
	client.setState(Client::CLOSED, 1200);
	CHECK_EQ(static_cast<std::size_t>(0), client.deadline());
	CHECK(!client.timedOut(1000000));
}

TEST(client, close_returns_the_slot_to_its_pristine_state)
{
	TestSocketPair	pair;
	Client			client;

	client.open(pair.first(), NULL, "peer", 0);
	client.input().append("request");
	client.output().append("response");
	client.parser().setBodyLimit(7UL);
	client.setKeepAlive(true);
	client.close();
	CHECK(!client.isOpen());
	CHECK_EQ(-1, client.fd());
	CHECK_EQ(Client::CLOSED, client.state());
	CHECK(client.input().empty());
	CHECK(client.output().empty());
	CHECK(client.peer().empty());
	CHECK_EQ(static_cast<std::size_t>(0), client.deadline());
	CHECK(!client.keepAlive());
	CHECK_EQ(static_cast<unsigned long>(RequestParser::DEFAULT_BODY_LIMIT),
		client.parser().bodyLimit());
	CHECK(!client.parser().headComplete());
}

TEST(client, keep_alive_is_off_until_the_response_sets_it)
{
	TestSocketPair	pair;
	Client			client;

	client.open(pair.first(), NULL, "peer", 0);
	CHECK(!client.keepAlive());
	client.setKeepAlive(true);
	CHECK(client.keepAlive());
	client.setKeepAlive(false);
	CHECK(!client.keepAlive());
}

TEST(client, open_closes_a_previous_socket)
{
	TestSocketPair	first;
	TestSocketPair	second;
	Client			client;
	char			buffer[1];

	client.open(first.first(), NULL, "one", 0);
	client.open(second.first(), NULL, "two", 0);
	CHECK(client.isOpen());
	CHECK_EQ(std::string("two"), client.peer());
	CHECK_EQ(static_cast<ssize_t>(0), ::read(first.second().get(), buffer, 1));
}

TEST(client, streams_a_file_in_budgeted_chunks)
{
	TestSocketPair	pair;
	Client			client;
	File			file;

	CHECK_EQ(File::OPENED,
		file.openRead("tests/fixtures/static/hello.txt"));
	client.open(pair.first(), NULL, "peer", 0);
	client.startFile(file, file.size());
	CHECK(client.hasFile());
	CHECK(!file.isOpen());
	CHECK(client.streamFile(5));
	CHECK_EQ(static_cast<std::size_t>(5), client.output().size());
	CHECK(client.hasFile());
	CHECK(!client.streamFile(1024));
	CHECK(!client.hasFile());
	CHECK_EQ(static_cast<std::size_t>(14), client.output().size());
	CHECK_EQ(std::string("hello fixture\n"), client.output().toString());
	CHECK(!client.streamFile(1));
}

TEST(client, close_releases_a_streamed_file)
{
	TestSocketPair	pair;
	Client			client;
	File			file;

	CHECK_EQ(File::OPENED,
		file.openRead("tests/fixtures/static/hello.txt"));
	client.open(pair.first(), NULL, "peer", 0);
	client.startFile(file, file.size());
	CHECK(client.hasFile());
	client.close();
	CHECK(!client.hasFile());
	CHECK(!client.isOpen());
}

TEST(client, a_zero_length_payload_never_opens_a_file)
{
	TestSocketPair	pair;
	Client			client;
	File			file;

	CHECK_EQ(File::OPENED,
		file.openRead("tests/fixtures/static/hello.txt"));
	client.open(pair.first(), NULL, "peer", 0);
	client.startFile(file, 0);
	CHECK(!client.hasFile());
	CHECK(!client.streamFile(10));
}
