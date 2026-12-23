#include "test_framework.hpp"
#include "HttpStatus.hpp"

#include <string>

static std::string	reasonOf(unsigned code)
{
	return (std::string(HttpStatus::reason(code)));
}

TEST(status, reason_phrases_match_rfc9110)
{
	CHECK_EQ(std::string("OK"), reasonOf(HttpStatus::HTTP_OK));
	CHECK_EQ(std::string("Created"), reasonOf(HttpStatus::HTTP_CREATED));
	CHECK_EQ(std::string("No Content"),
		reasonOf(HttpStatus::HTTP_NO_CONTENT));
	CHECK_EQ(std::string("Partial Content"),
		reasonOf(HttpStatus::HTTP_PARTIAL_CONTENT));
	CHECK_EQ(std::string("Moved Permanently"),
		reasonOf(HttpStatus::HTTP_MOVED_PERMANENTLY));
	CHECK_EQ(std::string("Found"), reasonOf(HttpStatus::HTTP_FOUND));
	CHECK_EQ(std::string("See Other"),
		reasonOf(HttpStatus::HTTP_SEE_OTHER));
	CHECK_EQ(std::string("Not Modified"),
		reasonOf(HttpStatus::HTTP_NOT_MODIFIED));
	CHECK_EQ(std::string("Temporary Redirect"),
		reasonOf(HttpStatus::HTTP_TEMPORARY_REDIRECT));
	CHECK_EQ(std::string("Permanent Redirect"),
		reasonOf(HttpStatus::HTTP_PERMANENT_REDIRECT));
	CHECK_EQ(std::string("Bad Request"),
		reasonOf(HttpStatus::HTTP_BAD_REQUEST));
	CHECK_EQ(std::string("Forbidden"), reasonOf(HttpStatus::HTTP_FORBIDDEN));
	CHECK_EQ(std::string("Not Found"), reasonOf(HttpStatus::HTTP_NOT_FOUND));
	CHECK_EQ(std::string("Method Not Allowed"),
		reasonOf(HttpStatus::HTTP_METHOD_NOT_ALLOWED));
	CHECK_EQ(std::string("Request Timeout"),
		reasonOf(HttpStatus::HTTP_REQUEST_TIMEOUT));
	CHECK_EQ(std::string("Conflict"), reasonOf(HttpStatus::HTTP_CONFLICT));
	CHECK_EQ(std::string("Length Required"),
		reasonOf(HttpStatus::HTTP_LENGTH_REQUIRED));
	CHECK_EQ(std::string("Content Too Large"),
		reasonOf(HttpStatus::HTTP_CONTENT_TOO_LARGE));
	CHECK_EQ(std::string("URI Too Long"),
		reasonOf(HttpStatus::HTTP_URI_TOO_LONG));
	CHECK_EQ(std::string("Request Header Fields Too Large"),
		reasonOf(HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE));
	CHECK_EQ(std::string("Internal Server Error"),
		reasonOf(HttpStatus::HTTP_INTERNAL_SERVER_ERROR));
	CHECK_EQ(std::string("Not Implemented"),
		reasonOf(HttpStatus::HTTP_NOT_IMPLEMENTED));
	CHECK_EQ(std::string("Bad Gateway"),
		reasonOf(HttpStatus::HTTP_BAD_GATEWAY));
	CHECK_EQ(std::string("Service Unavailable"),
		reasonOf(HttpStatus::HTTP_SERVICE_UNAVAILABLE));
	CHECK_EQ(std::string("Gateway Timeout"),
		reasonOf(HttpStatus::HTTP_GATEWAY_TIMEOUT));
	CHECK_EQ(std::string("HTTP Version Not Supported"),
		reasonOf(HttpStatus::HTTP_VERSION_NOT_SUPPORTED));
}

TEST(status, unknown_codes_are_explicit)
{
	CHECK_EQ(std::string("Unknown"), reasonOf(0));
	CHECK_EQ(std::string("Unknown"), reasonOf(418));
	CHECK_EQ(std::string("Unknown"), reasonOf(999));
}

TEST(status, body_rules)
{
	CHECK(HttpStatus::hasBody(HttpStatus::HTTP_OK));
	CHECK(HttpStatus::hasBody(HttpStatus::HTTP_NOT_FOUND));
	CHECK(!HttpStatus::hasBody(HttpStatus::HTTP_NO_CONTENT));
	CHECK(!HttpStatus::hasBody(HttpStatus::HTTP_NOT_MODIFIED));
}

TEST(status, classes)
{
	CHECK(HttpStatus::isSuccess(HttpStatus::HTTP_OK));
	CHECK(HttpStatus::isSuccess(HttpStatus::HTTP_NO_CONTENT));
	CHECK(!HttpStatus::isSuccess(HttpStatus::HTTP_MOVED_PERMANENTLY));
	CHECK(HttpStatus::isRedirect(HttpStatus::HTTP_MOVED_PERMANENTLY));
	CHECK(HttpStatus::isRedirect(HttpStatus::HTTP_FOUND));
	CHECK(HttpStatus::isRedirect(HttpStatus::HTTP_SEE_OTHER));
	CHECK(HttpStatus::isRedirect(HttpStatus::HTTP_TEMPORARY_REDIRECT));
	CHECK(HttpStatus::isRedirect(HttpStatus::HTTP_PERMANENT_REDIRECT));
	CHECK(!HttpStatus::isRedirect(HttpStatus::HTTP_NOT_MODIFIED));
	CHECK(HttpStatus::isError(HttpStatus::HTTP_BAD_REQUEST));
	CHECK(HttpStatus::isError(HttpStatus::HTTP_INTERNAL_SERVER_ERROR));
	CHECK(!HttpStatus::isError(HttpStatus::HTTP_MOVED_PERMANENTLY));
	CHECK(!HttpStatus::isError(HttpStatus::HTTP_OK));
}
