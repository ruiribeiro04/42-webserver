#include "test_framework.hpp"
#include "Error.hpp"
#include "Socket.hpp"
#include "support/TestPipe.hpp"

# include <fcntl.h>
# include <unistd.h>

TEST(socket, default_is_invalid)
{
	const Socket	socket;

	CHECK(!socket.valid());
	CHECK_EQ(-1, socket.get());
}

TEST(socket, closes_the_descriptor_on_destruction)
{
	int	fd = -1;

	{
		TestPipe	pipe;
		fd = pipe.releaseReadEnd();
		CHECK(fcntl(fd, F_GETFD) != -1);
		{
			const Socket	owned(fd);
			CHECK(owned.valid());
		}
	}
	CHECK_EQ(-1, fcntl(fd, F_GETFD));
}

TEST(socket, release_gives_up_ownership)
{
	TestPipe	pipe;
	Socket		owned(pipe.releaseReadEnd());
	const int	fd = owned.get();

	CHECK_EQ(fd, owned.release());
	CHECK(!owned.valid());
	CHECK_EQ(-1, owned.get());
	CHECK(fcntl(fd, F_GETFD) != -1);
	::close(fd);
}

TEST(socket, reset_closes_the_previous_descriptor)
{
	TestPipe	first;
	TestPipe	second;
	const int	firstFd = first.releaseReadEnd();
	const int	secondFd = second.releaseReadEnd();
	Socket		owned(firstFd);

	owned.reset(secondFd);
	CHECK_EQ(secondFd, owned.get());
	CHECK_EQ(-1, fcntl(firstFd, F_GETFD));
	owned.close();
	CHECK(!owned.valid());
	owned.close();
	CHECK(!owned.valid());
}

TEST(socket, reset_with_the_same_descriptor_keeps_it_open)
{
	TestPipe	pipe;
	const int	fd = pipe.releaseReadEnd();
	Socket		owned(fd);

	owned.reset(fd);
	CHECK_EQ(fd, owned.get());
	CHECK(fcntl(fd, F_GETFD) != -1);
	owned.close();
}

TEST(socket, swap_exchanges_descriptors)
{
	TestPipe	first;
	TestPipe	second;
	const int	firstFd = first.releaseReadEnd();
	const int	secondFd = second.releaseReadEnd();
	Socket		left(firstFd);
	Socket		right(secondFd);

	left.swap(right);
	CHECK_EQ(secondFd, left.get());
	CHECK_EQ(firstFd, right.get());
}

TEST(socket, sets_non_blocking)
{
	TestPipe	pipe;
	Socket		socket(pipe.releaseReadEnd());

	socket.setNonBlocking();
	const int	flags = fcntl(socket.get(), F_GETFL, 0);

	CHECK(flags != -1);
	CHECK((flags & O_NONBLOCK) != 0);
}

TEST(socket, sets_close_on_exec)
{
	TestPipe	pipe;
	Socket		socket(pipe.releaseReadEnd());

	socket.setCloseOnExec();
	const int	flags = fcntl(socket.get(), F_GETFD, 0);

	CHECK(flags != -1);
	CHECK((flags & FD_CLOEXEC) != 0);
}

TEST(socket, flag_setters_reject_invalid_descriptors)
{
	Socket	socket;

	CHECK_THROWS(socket.setNonBlocking(), Error);
	CHECK_THROWS(socket.setCloseOnExec(), Error);
}
