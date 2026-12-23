#include "test_framework.hpp"
#include "HttpMethod.hpp"
#include "Request.hpp"

# include <string>

static Request	buildRequest(void)
{
	Headers	headers;

	headers.add("Host", "example.com");
	headers.add("Content-Type", "text/plain");
	return (Request("POST", HttpMethod::POST, "/submit?x=1",
			Uri("/submit?x=1"), "example.com", 1, 1, headers, "payload",
			true, false));
}

TEST(request, default_is_empty)
{
	const Request	request;

	CHECK_EQ(std::string(""), request.method());
	CHECK_EQ(0, request.methodMask());
	CHECK_EQ(std::string(""), request.target());
	CHECK_EQ(std::string("/"), request.uri().path());
	CHECK_EQ(std::string(""), request.host());
	CHECK_EQ(0, request.majorVersion());
	CHECK_EQ(0, request.minorVersion());
	CHECK(request.headers().empty());
	CHECK_EQ(std::string(""), request.body());
	CHECK(!request.hasBody());
	CHECK(!request.keepAlive());
	CHECK(!request.expectsContinue());
}

TEST(request, exposes_every_parsed_field)
{
	const Request	request = buildRequest();

	CHECK_EQ(std::string("POST"), request.method());
	CHECK_EQ(HttpMethod::POST, request.methodMask());
	CHECK_EQ(std::string("/submit?x=1"), request.target());
	CHECK_EQ(std::string("/submit"), request.uri().path());
	CHECK_EQ(std::string("x=1"), request.uri().query());
	CHECK_EQ(std::string("example.com"), request.host());
	CHECK_EQ(1, request.majorVersion());
	CHECK_EQ(1, request.minorVersion());
	CHECK_EQ(static_cast<std::size_t>(2), request.headers().size());
	CHECK_EQ(std::string("payload"), request.body());
	CHECK(request.hasBody());
	CHECK(request.keepAlive());
	CHECK(!request.expectsContinue());
}

TEST(request, a_zero_length_body_is_not_a_body)
{
	Headers	headers;

	headers.add("Host", "example.com");
	const Request	request("GET", HttpMethod::GET, "/", Uri("/"),
			"example.com", 1, 1, headers, "", true, true);

	CHECK(!request.hasBody());
	CHECK(request.expectsContinue());
	CHECK(request.keepAlive());
}

TEST(request, copies_are_independent)
{
	Request	original = buildRequest();
	Request	copy(original);

	copy = Request();

	CHECK_EQ(std::string("POST"), original.method());
	CHECK_EQ(static_cast<std::size_t>(2), original.headers().size());
	CHECK_EQ(std::string("payload"), original.body());
	CHECK_EQ(std::string(""), copy.method());

	Request	assigned;

	assigned = original;
	CHECK_EQ(std::string("POST"), assigned.method());
	CHECK_EQ(std::string("/submit"), assigned.uri().path());
}

TEST(request, bodies_may_contain_nul_bytes)
{
	Headers	headers;

	headers.add("Host", "example.com");
	const std::string	body("a\0b", 3);
	const Request	request("POST", HttpMethod::POST, "/", Uri("/"),
			"example.com", 1, 1, headers, body, false, false);

	CHECK_EQ(static_cast<std::size_t>(3), request.body().size());
	CHECK_EQ(body, request.body());
	CHECK(request.hasBody());
}
