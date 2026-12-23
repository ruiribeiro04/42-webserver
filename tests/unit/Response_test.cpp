#include "test_framework.hpp"
#include "HttpStatus.hpp"
#include "Response.hpp"
#include "Version.hpp"

# include <cstddef>
# include <string>

static std::size_t	countOf(const std::string &text, const std::string &needle)
{
	std::size_t	count = 0;
	std::size_t	position = text.find(needle);

	while (position != std::string::npos)
	{
		++count;
		position = text.find(needle, position + needle.size());
	}
	return (count);
}

TEST(response, default_is_a_200_with_close)
{
	const Response	response;
	const std::string	wire = response.serialize();

	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK_EQ(static_cast<std::size_t>(0),
		wire.find("HTTP/1.1 200 OK\r\n"));
	CHECK(wire.find("Date: ") != std::string::npos);
	CHECK(wire.find("\r\nServer: ") != std::string::npos);
	CHECK(wire.find(std::string("Server: ") + Version::STRING)
		!= std::string::npos);
	CHECK(wire.find("\r\nContent-Length: 0\r\n") != std::string::npos);
	CHECK(wire.find("\r\nConnection: close\r\n\r\n") != std::string::npos);
}

TEST(response, body_and_keep_alive_reach_the_wire)
{
	Response	response(HttpStatus::HTTP_OK);

	response.setBody("hello");
	response.setKeepAlive(true);
	response.setHeader("Content-Type", "text/plain");
	const std::string	wire = response.serialize();

	CHECK(wire.find("\r\nContent-Length: 5\r\n") != std::string::npos);
	CHECK(wire.find("\r\nContent-Type: text/plain\r\n")
		!= std::string::npos);
	CHECK(wire.find("\r\nConnection: keep-alive\r\n") != std::string::npos);
	CHECK_EQ(std::string("hello"), wire.substr(wire.size() - 5));
}

TEST(response, head_only_drops_the_payload_but_keeps_the_length)
{
	Response	response;

	response.setBody("payload");
	response.setHeadOnly(true);
	const std::string	wire = response.serialize();

	CHECK(wire.find("\r\nContent-Length: 7\r\n") != std::string::npos);
	CHECK(wire.find("payload") == std::string::npos);
	CHECK_EQ(std::string("\r\n\r\n"), wire.substr(wire.size() - 4));
}

TEST(response, an_explicit_content_length_is_not_overwritten)
{
	Response	response;

	response.setBody("hi");
	response.setHeader("Content-Length", "9");
	const std::string	wire = response.serialize();

	CHECK(wire.find("\r\nContent-Length: 9\r\n") != std::string::npos);
	CHECK_EQ(static_cast<std::size_t>(1),
		countOf(wire, "Content-Length:"));
}

TEST(response, frameless_omits_content_length)
{
	Response	response;

	response.setFrameless(true);
	const std::string	wire = response.serialize();

	CHECK(wire.find("Content-Length:") == std::string::npos);
	CHECK(wire.find("Transfer-Encoding:") == std::string::npos);
}

TEST(response, add_header_preserves_duplicates)
{
	Response	response;

	response.addHeader("Set-Cookie", "a=1");
	response.addHeader("Set-Cookie", "b=2");
	const std::string	wire = response.serialize();

	CHECK_EQ(static_cast<std::size_t>(2), countOf(wire, "Set-Cookie:"));
	CHECK(wire.find("\r\nSet-Cookie: a=1\r\n") != std::string::npos);
	CHECK(wire.find("\r\nSet-Cookie: b=2\r\n") != std::string::npos);
}

TEST(response, set_header_replaces_a_previous_field)
{
	Response	response;

	response.setHeader("X-Tag", "one");
	response.setHeader("x-tag", "two");
	const std::string	wire = response.serialize();

	CHECK_EQ(static_cast<std::size_t>(1), countOf(wire, "-tag:"));
	CHECK(wire.find("x-tag: two") != std::string::npos);
}

TEST(response, status_without_a_body_gets_no_length)
{
	Response	response(HttpStatus::HTTP_NO_CONTENT);

	response.setBody("ignored");
	const std::string	wire = response.serialize();

	CHECK(wire.find("HTTP/1.1 204 No Content\r\n") == 0);
	CHECK(wire.find("Content-Length") == std::string::npos);
	CHECK(wire.find("ignored") == std::string::npos);
}

TEST(response, header_accessors_are_case_insensitive)
{
	Response	response;
	std::string	value;

	response.setHeader("Content-Type", "text/css");
	CHECK(response.hasHeader("content-type"));
	CHECK(response.getHeader("CONTENT-TYPE", value));
	CHECK_EQ(std::string("text/css"), value);
	CHECK(!response.getHeader("Set-Cookie", value));
	CHECK_EQ(std::string("text/css"), value);
}

TEST(response, copies_are_independent)
{
	Response	original(HttpStatus::HTTP_NOT_FOUND);

	original.setBody("missing");
	Response	copy(original);

	copy.setStatus(HttpStatus::HTTP_FORBIDDEN);
	copy.setBody("denied");
	CHECK_EQ(HttpStatus::HTTP_NOT_FOUND, original.status());
	CHECK_EQ(std::string("missing"), original.body());
	CHECK_EQ(HttpStatus::HTTP_FORBIDDEN, copy.status());

	Response	assigned;

	assigned = original;
	CHECK_EQ(HttpStatus::HTTP_NOT_FOUND, assigned.status());
	CHECK_EQ(std::string("missing"), assigned.body());
}
