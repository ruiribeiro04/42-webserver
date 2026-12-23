#include "test_framework.hpp"
#include "CgiHandler.hpp"
#include "Config.hpp"
#include "File.hpp"
#include "HttpMethod.hpp"
#include "Location.hpp"
#include "Request.hpp"
#include "ServerConfig.hpp"
#include "support/TempDir.hpp"

# include <cstddef>
# include <stdexcept>
# include <string>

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

static Config	cgiConfig(const TempDir &directory)
{
	return (Config::loadFromString("server { listen 127.0.0.1:8080; root "
			+ directory.child("www")
			+ "; location /cgi { cgi_ext .sh; cgi_path .sh /bin/sh;"
			" allow_methods GET POST; } }", "cgi-test.conf"));
}

static Request	makeRequest(const std::string &method,
	const std::string &target, const std::string &body)
{
	Headers	headers;

	headers.add("Host", "test");
	headers.add("X-Test", "one");
	return (Request(method, HttpMethod::fromName(method), target,
			Uri(target), "test", 1, 1, headers, body, false, false));
}

static std::string	runCgi(CgiHandler &handler)
{
	std::string	body;

	for (;;)
	{
		struct pollfd	entry;

		entry.fd = handler.outputFd();
		entry.events = POLLIN;
		entry.revents = 0;
		if (::poll(&entry, 1, 5000) <= 0)
		{
			throw std::runtime_error("CGI output timed out");
		}
		std::string	piece;

		if (!handler.readOutput(piece))
		{
			break;
		}
		body += piece;
	}
	return (body);
}

TEST(cgi_handler, parses_headers_and_the_body)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "hello.sh",
			"printf 'Content-Type: text/plain\\r\\nX-Tag: yes\\r\\n\\r\\nhello'\n");
	const Config	config = cgiConfig(directory);
	const Location	&location = config.serverAt(0).matchLocation("/cgi");
	CgiHandler		handler;
	std::string		contentType;

	handler.start(makeRequest("GET", "/cgi/hello.sh?a=1", ""), location,
		script, "/cgi/hello.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	CHECK(handler.outputFd() >= 0);
	CHECK(!handler.pumpInput());
	CHECK_EQ(std::string("hello"), runCgi(handler));
	CHECK(handler.headersReady());
	CHECK(!handler.malformed());
	CHECK_EQ(static_cast<unsigned>(200), handler.status());
	CHECK(handler.headers().get("Content-Type", contentType));
	CHECK_EQ(std::string("text/plain"), contentType);
	CHECK(handler.headers().has("X-Tag"));
}

TEST(cgi_handler, forwards_a_cgi_status)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "status.sh",
			"printf 'Status: 404 Not Found\\r\\n"
			"Content-Type: text/plain\\r\\n\\r\\nmissing'\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/status.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/status.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	CHECK_EQ(std::string("missing"), runCgi(handler));
	CHECK_EQ(static_cast<unsigned>(404), handler.status());
}

TEST(cgi_handler, builds_the_standard_environment)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "env.sh",
			"printf 'Content-Type: text/plain\\r\\n\\r\\n'\n"
			"printf '%s|%s|%s|%s|%s|%s' \"$REQUEST_METHOD\" \"$QUERY_STRING\" "
			"\"$HTTP_X_TEST\" \"$CONTENT_LENGTH\" \"$REMOTE_PORT\" "
			"\"$SERVER_PROTOCOL\"\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("POST", "/cgi/env.sh?q=1", "abcd"),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/env.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	CHECK_EQ(std::string("POST|q=1|one|4|54321|HTTP/1.1"),
		runCgi(handler));
	CHECK(handler.headersReady());
}

TEST(cgi_handler, honours_a_script_content_length)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "length.sh",
			"printf 'Content-Type: text/plain\\r\\nContent-Length: 5"
			"\\r\\n\\r\\nhelloEXTRA'\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/length.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/length.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	CHECK_EQ(std::string("hello"), runCgi(handler));
	CHECK(handler.hasContentLength());
	CHECK_EQ(static_cast<unsigned long>(5), handler.contentLength());
	CHECK_EQ(static_cast<unsigned long>(0), handler.contentRemaining());
}

TEST(cgi_handler, keeps_duplicate_cookies)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "cookies.sh",
			"printf 'Content-Type: text/plain\\r\\n"
			"Set-Cookie: a=1\\r\\nSet-Cookie: b=2\\r\\n\\r\\nok'\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/cookies.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/cookies.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	CHECK_EQ(std::string("ok"), runCgi(handler));
	CHECK_EQ(static_cast<std::size_t>(2),
		handler.headers().count("Set-Cookie"));
}

TEST(cgi_handler, rejects_an_invalid_script_content_length)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "badlen.sh",
			"printf 'Content-Type: text/plain\\r\\nContent-Length: x"
			"\\r\\n\\r\\nx'\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/badlen.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/badlen.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	(void)runCgi(handler);
	CHECK(handler.malformed());
}

TEST(cgi_handler, marks_a_malformed_header_block)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "bad.sh",
			"printf 'not a header\\r\\n\\r\\nx'\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/bad.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/bad.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	(void)runCgi(handler);
	CHECK(handler.malformed());
	CHECK(!handler.headersReady());
}

TEST(cgi_handler, end_of_output_without_headers_is_not_ready)
{
	const TempDir	directory;
	const std::string	script = writeScript(directory, "empty.sh",
			"exit 0\n");
	const Config	config = cgiConfig(directory);
	CgiHandler		handler;

	handler.start(makeRequest("GET", "/cgi/empty.sh", ""),
		config.serverAt(0).matchLocation("/cgi"), script,
		"/cgi/empty.sh", "/bin/sh", "127.0.0.1", 54321, 8080);
	(void)runCgi(handler);
	CHECK(!handler.headersReady());
	CHECK(!handler.malformed());
	handler.stop();
}
