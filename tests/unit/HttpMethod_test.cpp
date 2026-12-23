#include "test_framework.hpp"
#include "HttpMethod.hpp"

#include <string>

TEST(http_method, names_map_to_distinct_bits)
{
	CHECK_EQ(1, HttpMethod::GET);
	CHECK_EQ(2, HttpMethod::POST);
	CHECK_EQ(4, HttpMethod::DELETE);
	CHECK_EQ(8, HttpMethod::HEAD);
	CHECK_EQ(16, HttpMethod::PUT);
	CHECK_EQ(32, HttpMethod::PATCH);
	CHECK_EQ(64, HttpMethod::OPTIONS);
}

TEST(http_method, from_name_is_case_sensitive)
{
	CHECK_EQ(HttpMethod::GET, HttpMethod::fromName("GET"));
	CHECK_EQ(HttpMethod::POST, HttpMethod::fromName("POST"));
	CHECK_EQ(HttpMethod::DELETE, HttpMethod::fromName("DELETE"));
	CHECK_EQ(HttpMethod::HEAD, HttpMethod::fromName("HEAD"));
	CHECK_EQ(0, HttpMethod::fromName("get"));
	CHECK_EQ(0, HttpMethod::fromName("Get"));
	CHECK_EQ(0, HttpMethod::fromName(""));
	CHECK_EQ(0, HttpMethod::fromName("BREW"));
}

TEST(http_method, name_of_a_single_bit)
{
	CHECK_EQ(std::string("GET"), HttpMethod::name(HttpMethod::GET));
	CHECK_EQ(std::string("OPTIONS"), HttpMethod::name(HttpMethod::OPTIONS));
	CHECK_EQ(std::string(""), HttpMethod::name(0));
	CHECK_EQ(std::string(""),
		HttpMethod::name(HttpMethod::GET | HttpMethod::POST));
	CHECK_EQ(std::string(""), HttpMethod::name(1024));
}

TEST(http_method, join_is_stable_and_skips_unknown_bits)
{
	CHECK_EQ(std::string("GET, POST, DELETE"),
		HttpMethod::join(HttpMethod::GET | HttpMethod::POST
			| HttpMethod::DELETE));
	CHECK_EQ(std::string("HEAD, OPTIONS"),
		HttpMethod::join(HttpMethod::HEAD | HttpMethod::OPTIONS));
	CHECK_EQ(std::string("GET, PUT"),
		HttpMethod::join(HttpMethod::GET | HttpMethod::PUT | 1024));
	CHECK_EQ(std::string(""), HttpMethod::join(0));
}

TEST(http_method, allows_checks_the_mask)
{
	const int	methods = HttpMethod::GET | HttpMethod::POST;

	CHECK(HttpMethod::allows(methods, HttpMethod::GET));
	CHECK(HttpMethod::allows(methods, HttpMethod::POST));
	CHECK(!HttpMethod::allows(methods, HttpMethod::DELETE));
	CHECK(!HttpMethod::allows(0, HttpMethod::GET));
}
