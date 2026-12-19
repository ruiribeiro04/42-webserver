// Self-test of the unit-test framework itself (phase 0).
//
// It proves that registration, assertions, comparison reporting and exception
// checking work, so later phases can trust a red/green signal.

#include "test_framework.hpp"

#include <stdexcept>
#include <string>

TEST(framework, registers_and_runs)
{
	CHECK(true);
	CHECK(1 + 1 == 2);
	CHECK_EQ(42, 6 * 7);
	CHECK_EQ(std::string("webserv"), std::string("webserv"));
}

TEST(framework, detects_thrown_exceptions)
{
	CHECK_THROWS(throw std::runtime_error("boom"), std::runtime_error);
}

TEST(framework, assertion_failure_carries_location)
{
	try
	{
		CHECK_EQ(1, 2);
	}
	catch (const testfw::AssertionFailure &failure)
	{
		const std::string	message = failure.what();
		CHECK(message.find("framework_selftest.cpp") != std::string::npos);
		CHECK(message.find("1 == 2") != std::string::npos);
		return;
	}
	CHECK(false);
}
