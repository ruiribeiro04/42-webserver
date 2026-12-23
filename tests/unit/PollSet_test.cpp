#include "test_framework.hpp"
#include "Error.hpp"
#include "PollSet.hpp"
#include "Socket.hpp"
#include "support/TestPipe.hpp"

# include <cstddef>

# include <sys/socket.h>
# include <unistd.h>

TEST(poll_set, starts_empty)
{
	const PollSet	set;

	CHECK_EQ(static_cast<std::size_t>(0), set.size());
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
	CHECK(!set.contains(0));
}

TEST(poll_set, registers_and_reports_descriptors)
{
	TestPipeGroup	group(2);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.add(group.readEnd(1), PollSet::READABLE | PollSet::WRITABLE);
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
	CHECK(set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(1)));
	CHECK(!set.contains(group.writeEnd(0)));
}

TEST(poll_set, rejects_negative_and_duplicate_descriptors)
{
	TestPipeGroup	group(1);
	PollSet			set;

	CHECK_THROWS(set.add(-1, PollSet::READABLE), Error);
	set.add(group.readEnd(0), PollSet::READABLE);
	CHECK_THROWS(set.add(group.readEnd(0), PollSet::WRITABLE), Error);
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
}

TEST(poll_set, remove_reports_whether_the_descriptor_was_registered)
{
	TestPipeGroup	group(2);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.add(group.readEnd(1), PollSet::READABLE);
	CHECK(set.remove(group.readEnd(0)));
	CHECK(!set.remove(group.readEnd(0)));
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
	CHECK(!set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(1)));
}

TEST(poll_set, remove_keeps_the_swapped_entry_addressable)
{
	TestPipeGroup	group(3);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.add(group.readEnd(1), PollSet::READABLE);
	set.add(group.readEnd(2), PollSet::READABLE);
	CHECK(set.remove(group.writeEnd(0)) == false);
	CHECK(set.remove(group.readEnd(1)));
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
	CHECK(set.contains(group.readEnd(0)));
	CHECK(set.contains(group.readEnd(2)));
	set.setEvents(group.readEnd(2), PollSet::WRITABLE);
	CHECK_EQ(static_cast<std::size_t>(2), set.size());
}

TEST(poll_set, set_events_requires_a_registered_descriptor)
{
	TestPipeGroup	group(1);
	PollSet			set;

	CHECK_THROWS(set.setEvents(group.readEnd(0), PollSet::READABLE), Error);
}

TEST(poll_set, wait_with_nothing_ready_times_out)
{
	TestPipeGroup	group(2);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.add(group.readEnd(1), PollSet::READABLE);
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
}

TEST(poll_set, reports_readable_data)
{
	TestPipeGroup	group(1);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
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
	TestPipeGroup	group(1);
	PollSet			set;

	set.add(group.writeEnd(0), PollSet::WRITABLE);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isWritable(0));
	CHECK(!set.isReadable(0));
}

TEST(poll_set, socketpair_reports_both_directions)
{
	int			fds[2];
	Socket		left;
	Socket		right;
	PollSet		set;

	CHECK_EQ(0, ::socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
	left.reset(fds[0]);
	right.reset(fds[1]);
	set.add(left.get(), PollSet::READABLE | PollSet::WRITABLE);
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
	int			fds[2];
	Socket		left;
	Socket		right;
	PollSet		set;

	CHECK_EQ(0, ::socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
	left.reset(fds[0]);
	right.reset(fds[1]);
	set.add(left.get(), PollSet::READABLE);
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	set.setEvents(left.get(), PollSet::WRITABLE);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isWritable(0));
}

TEST(poll_set, reports_hangup_when_the_peer_closes)
{
	TestPipe	pipe;
	PollSet		set;

	set.add(pipe.readEnd(), PollSet::READABLE);
	pipe.closeWriteEnd();
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK_EQ(pipe.readEnd(), set.readyFd(0));
	CHECK(set.isHangup(0));
}

TEST(poll_set, reports_invalid_descriptors)
{
	TestPipe	pipe;
	PollSet		set;
	const int	fd = pipe.releaseReadEnd();

	set.add(fd, PollSet::READABLE);
	::close(fd);
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isInvalid(0));
}

TEST(poll_set, reports_every_ready_descriptor_in_registration_order)
{
	TestPipeGroup	group(64);
	PollSet			set;

	for (std::size_t index = 0; index < group.size(); ++index)
	{
		set.add(group.readEnd(index), PollSet::READABLE);
	}
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(3), "a", 1));
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(41), "b", 1));

	const std::size_t	ready = set.wait(0);

	CHECK_EQ(static_cast<std::size_t>(2), ready);
	CHECK_EQ(group.readEnd(3), set.readyFd(0));
	CHECK_EQ(group.readEnd(41), set.readyFd(1));
	for (std::size_t index = 0; index < ready; ++index)
	{
		CHECK(set.isReadable(index));
	}
}

TEST(poll_set, snapshot_survives_structural_changes)
{
	TestPipeGroup	group(2);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.add(group.readEnd(1), PollSet::READABLE);
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(0), "a", 1));
	CHECK_EQ(static_cast<std::size_t>(1), write(group.writeEnd(1), "b", 1));
	CHECK_EQ(static_cast<std::size_t>(2), set.wait(0));
	CHECK_EQ(group.readEnd(0), set.readyFd(0));
	CHECK_EQ(group.readEnd(1), set.readyFd(1));

	CHECK(set.remove(group.readEnd(0)));
	set.add(group.writeEnd(0), PollSet::WRITABLE);
	CHECK_EQ(static_cast<std::size_t>(2), set.readyCount());
	CHECK_EQ(group.readEnd(0), set.readyFd(0));
	CHECK_EQ(group.readEnd(1), set.readyFd(1));

	// The snapshot is replaced by the next wait(); an empty set times out.
	CHECK(set.remove(group.readEnd(1)));
	CHECK(set.remove(group.writeEnd(0)));
	CHECK_EQ(static_cast<std::size_t>(0), set.wait(0));
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
}

TEST(poll_set, generation_rejects_a_reused_descriptor)
{
	TestPipeGroup	group(1);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	CHECK_EQ(static_cast<std::size_t>(1),
		write(group.writeEnd(0), "a", 1));
	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isCurrent(0));

	CHECK(set.remove(group.readEnd(0)));
	set.add(group.readEnd(0), PollSet::READABLE);
	CHECK(!set.isCurrent(0));

	CHECK_EQ(static_cast<std::size_t>(1), set.wait(0));
	CHECK(set.isCurrent(0));
}

TEST(poll_set, snapshot_accessors_are_bounds_checked)
{
	PollSet	set;

	CHECK_THROWS(set.readyFd(0), Error);
	CHECK_THROWS(set.readyEvents(0), Error);
	CHECK_THROWS(set.isReadable(0), Error);
	CHECK_THROWS(set.isWritable(0), Error);
	CHECK_THROWS(set.isHangup(0), Error);
	CHECK_THROWS(set.hasError(0), Error);
	CHECK_THROWS(set.isInvalid(0), Error);
	CHECK_THROWS(set.isCurrent(0), Error);
}

TEST(poll_set, clear_forgets_everything)
{
	TestPipeGroup	group(1);
	PollSet			set;

	set.add(group.readEnd(0), PollSet::READABLE);
	set.clear();
	CHECK_EQ(static_cast<std::size_t>(0), set.size());
	CHECK_EQ(static_cast<std::size_t>(0), set.readyCount());
	CHECK(!set.contains(group.readEnd(0)));
	set.add(group.readEnd(0), PollSet::READABLE);
	CHECK_EQ(static_cast<std::size_t>(1), set.size());
}
