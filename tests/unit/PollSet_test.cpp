#include "test_framework.hpp"
#include "platform/PollSet.hpp"
#include "platform/SocketFd.hpp"
#include "support/Pipe.hpp"
#include "util/Error.hpp"

# include <cstddef>

# include <sys/socket.h>
# include <unistd.h>

namespace platform = webserv::platform;

TEST(poll_set, starts_empty)
{
	const platform::PollSet	set;

	CHECK_EQ(static_cast<std::size_t>(0), set.size());
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
	CHECK(!set.contains(0));
}

TEST(poll_set, registers_and_reports_descriptors)
{
	testfw::PipeGroup		group(2);
	platform::PollSet		set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.add(group.readEnd(1), platform::PollSet::Readable | platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
	CHECK(set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(1)));
	CHECK(!set.contains(group.writeEnd(0)));
}

TEST(poll_set, rejects_negative_and_duplicate_descriptors)
{
	testfw::PipeGroup	group(1);
	platform::PollSet	set;

	CHECK_THROWS(set.add(-1, platform::PollSet::Readable), webserv::util::Error);
	set.add(group.readEnd(0), platform::PollSet::Readable);
	CHECK_THROWS(set.add(group.readEnd(0), platform::PollSet::Writable),
		webserv::util::Error);
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
}

TEST(poll_set, remove_reports_whether_the_descriptor_was_registered)
{
	testfw::PipeGroup	group(2);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.add(group.readEnd(1), platform::PollSet::Readable);
	CHECK(set.remove(group.readEnd(0)));
	CHECK(!set.remove(group.readEnd(0)));
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
	CHECK(!set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(1)));
}

TEST(poll_set, remove_keeps_the_swapped_entry_addressable)
{
	testfw::PipeGroup	group(3);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.add(group.readEnd(1), platform::PollSet::Readable);
	set.add(group.readEnd(2), platform::PollSet::Readable);
	CHECK(set.remove(group.writeEnd(0)) == false);
	CHECK(set.remove(group.readEnd(1)));
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
	CHECK(set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(2)));
	set.setEvents(group.readEnd(2), platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
}

TEST(poll_set, set_events_requires_a_registered_descriptor)
{
	testfw::PipeGroup	group(1);
	platform::PollSet	set;

	CHECK_THROWS(set.setEvents(group.readEnd(0), platform::PollSet::Readable),
		webserv::util::Error);
}

TEST(poll_set, wait_with_nothing_ready_times_out)
{
	testfw::PipeGroup	group(2);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.add(group.readEnd(1), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
}

TEST(poll_set, reports_readable_data)
{
	testfw::PipeGroup	group(1);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(0), "x", 1));

	const std::size_t	ready = set.wait(0);

	CHECK_EQ(static_cast<std::size_t>(1), ready);
	CHECK_EQ(ready, set.readyCount());
	CHECK_EQ(group.readEnd(0), set.readyFd(0));
	CHECK(set.isReadable(0));
	CHECK(!set.isWritable(0));
	CHECK(!set.isHangup(0));
	CHECK(!set.hasError(0));
	CHECK(!set.isInvalid(0));
}

TEST(poll_set, reports_writable_descriptors)
{
	testfw::PipeGroup	group(1);
	platform::PollSet	set;

	set.add(group.writeEnd(0), platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isWritable(0));
	CHECK(!set.isReadable(0));
}

TEST(poll_set, socketpair_reports_both_directions)
{
	int						fds[2];
	platform::SocketFd		left;
	platform::SocketFd		right;
	platform::PollSet		set;

	CHECK_EQ(0, ::socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
	left.reset(fds[0]);
	right.reset(fds[1]);
	set.add(left.get(), platform::PollSet::Readable | platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isWritable(0));
	CHECK(!set.isReadable(0));

	CHECK_EQ(1, static_cast<int>(::write(right.get(), "x", 1)));
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isReadable(0));
	CHECK(set.isWritable(0));
}

TEST(poll_set, set_events_changes_the_interest_set)
{
	int					fds[2];
	platform::SocketFd	left;
	platform::SocketFd	right;
	platform::PollSet	set;

	CHECK_EQ(0, ::socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
	left.reset(fds[0]);
	right.reset(fds[1]);
	set.add(left.get(), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	set.setEvents(left.get(), platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isWritable(0));
}

TEST(poll_set, reports_hangup_when_the_peer_closes)
{
	testfw::Pipe			pipe;
	platform::PollSet	set;

	set.add(pipe.readEnd(), platform::PollSet::Readable);
	pipe.closeWriteEnd();
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK_EQ(pipe.readEnd(), set.readyFd(0));
	CHECK(set.isHangup(0));
}

TEST(poll_set, reports_invalid_descriptors)
{
	testfw::Pipe			pipe;
	platform::PollSet	set;
	const int			fd = pipe.releaseReadEnd();

	set.add(fd, platform::PollSet::Readable);
	::close(fd);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isInvalid(0));
}

TEST(poll_set, reports_every_ready_descriptor_in_registration_order)
{
	testfw::PipeGroup	group(64);
	platform::PollSet	set;

	for (std::size_t index = 0; index < group.size(); ++index)
		set.add(group.readEnd(index), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(3), "a", 1));
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(41), "b", 1));

	const std::size_t	ready = set.wait(0);

	CHECK_EQ(static_cast<std::size_t>(2), ready);
	CHECK_EQ(group.readEnd(3), set.readyFd(0));
	CHECK_EQ(group.readEnd(41), set.readyFd(1));
	for (std::size_t index = 0; index < ready; ++index)
		CHECK(set.isReadable(index));
}

TEST(poll_set, snapshot_survives_structural_changes)
{
	testfw::PipeGroup	group(2);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.add(group.readEnd(1), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(0), "a", 1));
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(1), "b", 1));
	CHECK_EQ(static_cast<std::size_t>(2), set.wait(0));
	CHECK_EQ(group.readEnd(0), set.readyFd(0));
	CHECK_EQ(group.readEnd(1), set.readyFd(1));

	CHECK(set.remove(group.readEnd(0)));
	set.add(group.writeEnd(0), platform::PollSet::Writable);
	CHECK_EQ(static_cast<std::size_t>(2), set.readyCount());
	CHECK_EQ(group.readEnd(0), set.readyFd(0));
	CHECK_EQ(group.readEnd(1), set.readyFd(1));

	// The snapshot is replaced by the next wait(); an empty set times out.
	CHECK(set.remove(group.readEnd(1)));
	CHECK(set.remove(group.writeEnd(0)));
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
}

TEST(poll_set, snapshot_accessors_are_bounds_checked)
{
	platform::PollSet	set;

	CHECK_THROWS(set.readyFd(0), webserv::util::Error);
	CHECK_THROWS(set.readyEvents(0), webserv::util::Error);
	CHECK_THROWS(set.isReadable(0), webserv::util::Error);
	CHECK_THROWS(set.isWritable(0), webserv::util::Error);
	CHECK_THROWS(set.isHangup(0), webserv::util::Error);
	CHECK_THROWS(set.hasError(0), webserv::util::Error);
	CHECK_THROWS(set.isInvalid(0), webserv::util::Error);
}

TEST(poll_set, clear_forgets_everything)
{
	testfw::PipeGroup	group(1);
	platform::PollSet	set;

	set.add(group.readEnd(0), platform::PollSet::Readable);
	set.clear();
	CHECK_EQ(static_cast<std::size_t>(0), set.size());
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
	CHECK(!set.contains(group.readEnd(0)));
	set.add(group.readEnd(0), platform::PollSet::Readable);
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
}
