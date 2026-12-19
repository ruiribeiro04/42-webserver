#include "test_framework.hpp"
#include "platform/SocketFd.hpp"
#include "support/Pipe.hpp"
#include "util/Error.hpp"

# include <fcntl.h>
# include <unistd.h>

namespace platform = webserv::platform;

TEST(socket_fd, default_is_invalid)
{
	const platform::SocketFd	fd;

	CHECK(!fd.valid());
	CHECK_EQ(-1, fd.get());
}

TEST(socket_fd, closes_the_descriptor_on_destruction)
{
	int	fd = -1;

	{
		testfw::Pipe	pipe;
		fd = pipe.releaseReadEnd();
		CHECK(fcntl(fd, F_GETFD) != -1);
		{
			const platform::SocketFd	owned(fd);
			CHECK(owned.valid());
		}
	}
	CHECK_EQ(-1, fcntl(fd, F_GETFD));
}

TEST(socket_fd, release_gives_up_ownership)
{
	testfw::Pipe				pipe;
	platform::SocketFd			owned(pipe.releaseReadEnd());
	const int					fd = owned.get();

	CHECK_EQ(fd, owned.release());
	CHECK(!owned.valid());
	CHECK_EQ(-1, owned.get());
	CHECK(fcntl(fd, F_GETFD) != -1);
	::close(fd);
}

TEST(socket_fd, reset_closes_the_previous_descriptor)
{
	testfw::Pipe	first;
	testfw::Pipe	second;
	const int		firstFd = first.releaseReadEnd();
	const int		secondFd = second.releaseReadEnd();
	platform::SocketFd	owned(firstFd);

	owned.reset(secondFd);
	CHECK_EQ(secondFd, owned.get());
	CHECK_EQ(-1, fcntl(firstFd, F_GETFD));
	owned.close();
	CHECK(!owned.valid());
	owned.close();
	CHECK(!owned.valid());
}

TEST(socket_fd, reset_with_the_same_descriptor_keeps_it_open)
{
	testfw::Pipe			pipe;
	const int				fd = pipe.releaseReadEnd();
	platform::SocketFd		owned(fd);

	owned.reset(fd);
	CHECK_EQ(fd, owned.get());
	CHECK(fcntl(fd, F_GETFD) != -1);
	owned.close();
}

TEST(socket_fd, swap_exchanges_descriptors)
{
	testfw::Pipe			first;
	testfw::Pipe			second;
	const int				firstFd = first.releaseReadEnd();
	const int				secondFd = second.releaseReadEnd();
	platform::SocketFd		left(firstFd);
	platform::SocketFd		right(secondFd);

	left.swap(right);
	CHECK_EQ(secondFd, left.get());
	CHECK_EQ(firstFd, right.get());
}

TEST(socket_fd, sets_non_blocking)
{
	testfw::Pipe		pipe;
	platform::SocketFd	fd(pipe.releaseReadEnd());

	fd.setNonBlocking();
	const int	flags = fcntl(fd.get(), F_GETFL, 0);

	CHECK(flags != -1);
	CHECK((flags & O_NONBLOCK) != 0);
}

TEST(socket_fd, sets_close_on_exec)
{
	testfw::Pipe		pipe;
	platform::SocketFd	fd(pipe.releaseReadEnd());

	fd.setCloseOnExec();
	const int	flags = fcntl(fd.get(), F_GETFD, 0);

	CHECK(flags != -1);
	CHECK((flags & FD_CLOEXEC) != 0);
}

TEST(socket_fd, flag_setters_reject_invalid_descriptors)
{
	platform::SocketFd	fd;

	CHECK_THROWS(fd.setNonBlocking(), webserv::util::Error);
	CHECK_THROWS(fd.setCloseOnExec(), webserv::util::Error);
}
