#include "test_framework.hpp"
#include "util/Error.hpp"

#include <cerrno>
#include <exception>
#include <string>

TEST(error, what_returns_the_owned_message)
{
	const webserv::util::Error	error("boom");

	CHECK_EQ(std::string("boom"), std::string(error.what()));
}

TEST(error, copy_and_assignment_keep_the_message)
{
	const webserv::util::Error	original("original");
	webserv::util::Error		copied(original);
	webserv::util::Error		assigned("something else");

	assigned = original;
	CHECK_EQ(std::string("original"), std::string(copied.what()));
	CHECK_EQ(std::string("original"), std::string(assigned.what()));
}

TEST(error, system_error_carries_context_and_number)
{
	const webserv::util::SystemError	error("fcntl", ENOENT);
	const std::string					message(error.what());

	CHECK_EQ(ENOENT, error.errorNumber());
	CHECK(message.find("fcntl") != std::string::npos);
	CHECK(message.find("No such file") != std::string::npos);
}

TEST(error, is_catchable_as_std_exception)
{
	bool	caught = false;

	try
	{
		throw webserv::util::SystemError("bind", EACCES);
	}
	catch (const std::exception &exception)
	{
		caught = true;
		CHECK(std::string(exception.what()).find("bind") != std::string::npos);
	}
	CHECK(caught);
}

TEST(error, system_error_assignment_keeps_both_fields)
{
	webserv::util::SystemError	first("first", EACCES);
	webserv::util::SystemError	second("second", ENOENT);

	second = first;
	CHECK_EQ(EACCES, second.errorNumber());
	CHECK(std::string(second.what()).find("first") != std::string::npos);
}
