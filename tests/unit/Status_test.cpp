#include "test_framework.hpp"
#include "http/Status.hpp"

#include <string>

namespace http = webserv::http;

TEST(status, reason_phrases_match_rfc9110)
{
	CHECK_EQ(std::string("OK"), std::string(http::Status::reason(http::Status::Ok)));
	CHECK_EQ(std::string("Created"), std::string(http::Status::reason(http::Status::Created)));
	CHECK_EQ(std::string("No Content"), std::string(http::Status::reason(http::Status::NoContent)));
	CHECK_EQ(std::string("Partial Content"), std::string(http::Status::reason(http::Status::PartialContent)));
	CHECK_EQ(std::string("Moved Permanently"), std::string(http::Status::reason(http::Status::MovedPermanently)));
	CHECK_EQ(std::string("Found"), std::string(http::Status::reason(http::Status::Found)));
	CHECK_EQ(std::string("Not Modified"), std::string(http::Status::reason(http::Status::NotModified)));
	CHECK_EQ(std::string("Bad Request"), std::string(http::Status::reason(http::Status::BadRequest)));
	CHECK_EQ(std::string("Forbidden"), std::string(http::Status::reason(http::Status::Forbidden)));
	CHECK_EQ(std::string("Not Found"), std::string(http::Status::reason(http::Status::NotFound)));
	CHECK_EQ(std::string("Method Not Allowed"), std::string(http::Status::reason(http::Status::MethodNotAllowed)));
	CHECK_EQ(std::string("Request Timeout"), std::string(http::Status::reason(http::Status::RequestTimeout)));
	CHECK_EQ(std::string("Conflict"), std::string(http::Status::reason(http::Status::Conflict)));
	CHECK_EQ(std::string("Length Required"), std::string(http::Status::reason(http::Status::LengthRequired)));
	CHECK_EQ(std::string("Content Too Large"), std::string(http::Status::reason(http::Status::ContentTooLarge)));
	CHECK_EQ(std::string("URI Too Long"), std::string(http::Status::reason(http::Status::UriTooLong)));
	CHECK_EQ(std::string("Request Header Fields Too Large"),
		std::string(http::Status::reason(http::Status::RequestHeaderFieldsTooLarge)));
	CHECK_EQ(std::string("Internal Server Error"),
		std::string(http::Status::reason(http::Status::InternalServerError)));
	CHECK_EQ(std::string("Not Implemented"), std::string(http::Status::reason(http::Status::NotImplemented)));
	CHECK_EQ(std::string("Bad Gateway"), std::string(http::Status::reason(http::Status::BadGateway)));
	CHECK_EQ(std::string("Service Unavailable"),
		std::string(http::Status::reason(http::Status::ServiceUnavailable)));
	CHECK_EQ(std::string("Gateway Timeout"), std::string(http::Status::reason(http::Status::GatewayTimeout)));
	CHECK_EQ(std::string("HTTP Version Not Supported"),
		std::string(http::Status::reason(http::Status::HttpVersionNotSupported)));
}

TEST(status, unknown_codes_are_explicit)
{
	CHECK_EQ(std::string("Unknown"), std::string(http::Status::reason(0)));
	CHECK_EQ(std::string("Unknown"), std::string(http::Status::reason(418)));
	CHECK_EQ(std::string("Unknown"), std::string(http::Status::reason(999)));
}

TEST(status, body_rules)
{
	CHECK(http::Status::hasBody(http::Status::Ok));
	CHECK(http::Status::hasBody(http::Status::NotFound));
	CHECK(!http::Status::hasBody(http::Status::NoContent));
	CHECK(!http::Status::hasBody(http::Status::NotModified));
}

TEST(status, classes)
{
	CHECK(http::Status::isSuccess(http::Status::Ok));
	CHECK(http::Status::isSuccess(http::Status::NoContent));
	CHECK(!http::Status::isSuccess(http::Status::MovedPermanently));
	CHECK(http::Status::isRedirect(http::Status::MovedPermanently));
	CHECK(http::Status::isRedirect(http::Status::Found));
	CHECK(!http::Status::isRedirect(http::Status::NotModified));
	CHECK(http::Status::isError(http::Status::BadRequest));
	CHECK(http::Status::isError(http::Status::InternalServerError));
	CHECK(!http::Status::isError(http::Status::MovedPermanently));
	CHECK(!http::Status::isError(http::Status::Ok));
}
