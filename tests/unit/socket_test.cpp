#include "test_helpers.hpp"

#include "network/Socket.hpp"

#include <exception>

#include <fcntl.h>
#include <unistd.h>

TEST(socket, configures_a_descriptor)
{
	int ends[2] = {-1, -1};

	CHECK_EQ(pipe(ends), 0);
	CHECK(setNonBlocking(ends[0]));
	CHECK(setCloseOnExec(ends[0]));
	CHECK((fcntl(ends[0], F_GETFL) & O_NONBLOCK) != 0);
	CHECK((fcntl(ends[0], F_GETFD) & FD_CLOEXEC) != 0);
	CHECK((fcntl(ends[1], F_GETFL) & O_NONBLOCK) == 0);
	close(ends[0]);
	close(ends[1]);
}

TEST(socket, reports_a_descriptor_that_cannot_be_configured)
{
	CHECK(!setNonBlocking(-1));
	CHECK(!setCloseOnExec(-1));
}

TEST(socket, an_address_of_another_machine_is_an_error)
{
	ListenAddress address;
	std::string message;

	address.host = "192.0.2.1";
	address.port = 8080;
	try
	{
		openListeningSocket(address);
	}
	catch (const std::exception &error)
	{
		message = error.what();
	}
	CHECK(message.find("cannot listen on 192.0.2.1:8080: ") == 0);
}
