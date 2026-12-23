#include "test_framework.hpp"
#include "CgiProcess.hpp"
#include "File.hpp"
#include "support/TempDir.hpp"

# include <cstddef>
# include <stdexcept>
# include <string>
# include <vector>

# include <poll.h>

static std::string	writeScript(const TempDir &directory,
	const std::string &name, const std::string &contents)
{
	const std::string	path = directory.child(name);
	File				file;

	if (file.create(path) != File::OPENED)
	{
		throw std::runtime_error("cannot create the test script");
	}
	file.write(contents);
	return (path);
}

// Reads until the child closes stdout. poll() keeps the non-blocking read
// honest, exactly as the event loop does.
static std::string	readAll(CgiProcess &process)
{
	std::string	output;

	for (;;)
	{
		struct pollfd	entry;

		entry.fd = process.outputFd();
		entry.events = POLLIN;
		entry.revents = 0;
		const int	ready = ::poll(&entry, 1, 5000);

		if (ready <= 0)
		{
			throw std::runtime_error("CGI output timed out");
		}
		char		buffer[4096];
		std::size_t	count = 0;

		if (!process.readOutput(buffer, sizeof(buffer), count))
		{
			return (output);
		}
		output.append(buffer, count);
	}
}

TEST(cgi_process, runs_a_shell_script_and_reaps_it)
{
	const TempDir	directory;
	const std::string	path = writeScript(directory, "hello.sh",
			"printf 'Content-Type: text/plain\\r\\n\\r\\nhello\\n'\n");
	CgiProcess		process;
	std::vector<std::string>	environment;

	environment.push_back("PATH=/bin:/usr/bin");
	process.start("/bin/sh", path, environment, "");
	CHECK(process.running());
	CHECK(process.outputFd() >= 0);
	CHECK(!process.pumpInput());
	CHECK_EQ(std::string("Content-Type: text/plain\r\n\r\nhello\n"),
		readAll(process));
	int	status = 0;

	CHECK(process.reap(status));
	CHECK(!process.running());
	CHECK(!process.reap(status));
}

TEST(cgi_process, feeds_the_request_body_to_stdin)
{
	const TempDir	directory;
	const std::string	path = writeScript(directory, "cat.sh",
			"printf 'Content-Type: text/plain\\r\\n\\r\\n'\n"
			"read line\n"
			"printf '%s' \"$line\"\n");
	CgiProcess		process;
	std::vector<std::string>	environment;

	environment.push_back("PATH=/bin:/usr/bin");
	process.start("/bin/sh", path, environment, "payload\n");
	while (process.pumpInput())
	{
	}
	CHECK(process.inputFd() < 0);
	CHECK_EQ(std::string("Content-Type: text/plain\r\n\r\npayload"),
		readAll(process));
}

TEST(cgi_process, terminate_kills_a_running_child)
{
	const TempDir	directory;
	const std::string	path = writeScript(directory, "sleep.sh",
			"sleep 30\n");
	CgiProcess		process;
	std::vector<std::string>	environment;

	process.start("/bin/sh", path, environment, "");
	CHECK(process.running());
	process.terminate();
	CHECK(!process.running());
	CHECK(process.reaped());
	CHECK(process.outputFd() < 0);
	CHECK(process.inputFd() < 0);
}

TEST(cgi_process, a_failing_exec_is_reported_by_eof)
{
	const TempDir	directory;
	CgiProcess		process;
	std::vector<std::string>	environment;

	process.start("/nonexistent/interpreter",
		directory.child("missing.sh"), environment, "");
	CHECK(!process.pumpInput());
	char		buffer[16];
	std::size_t	count = 0;

	CHECK(!process.readOutput(buffer, sizeof(buffer), count));
	process.terminate();
	CHECK(!process.running());
}
