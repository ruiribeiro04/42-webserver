#include "test_framework.hpp"
#include "Client.hpp"
#include "Config.hpp"
#include "Error.hpp"
#include "Listener.hpp"
#include "Server.hpp"
#include "Signals.hpp"
#include "Str.hpp"
#include "support/TestSocket.hpp"

# include <cstddef>
# include <string>

# include <signal.h>

static int	freePort(void)
{
	Listener	probe(Listen("127.0.0.1", 0));

	return (probe.port());
}

static std::string	listenLine(int port)
{
	return ("listen 127.0.0.1:"
		+ Str::fromUnsigned(static_cast<unsigned long>(port)) + ";");
}

static Config	singleServer(int port)
{
	return (Config::loadFromString("server { " + listenLine(port)
			+ " root www; }", "server-test.conf"));
}

static Config	twoServers(int first, int second)
{
	return (Config::loadFromString("server { " + listenLine(first)
			+ " root www; } server { " + listenLine(second)
			+ " root www; }", "server-test.conf"));
}

static std::string	exchange(Server &server, int port)
{
	Socket	client;

	connectToLoopback(port, client);
	sendAll(client.get(), "GET / HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	for (int step = 0; step < 50; ++step)
	{
		server.step(0);
	}
	return (readUntilEof(client.get()));
}

static void	drive(Server &server)
{
	for (int step = 0; step < 50; ++step)
	{
		server.step(0);
	}
}

static std::size_t	countOccurrences(const std::string &text,
	const std::string &needle)
{
	std::size_t	count = 0;
	std::size_t	position = text.find(needle);

	while (position != std::string::npos)
	{
		++count;
		position = text.find(needle, position + needle.size());
	}
	return (count);
}

TEST(server, serves_the_static_site_on_two_ports)
{
	const int	first = freePort();
	const int	second = freePort();
	const Config	config = twoServers(first, second);
	Server		server(config);

	CHECK_EQ(static_cast<std::size_t>(0), server.listenerCount());
	server.open();
	CHECK_EQ(static_cast<std::size_t>(2), server.listenerCount());
	CHECK_EQ(first, server.listenerPort(0));
	CHECK_EQ(second, server.listenerPort(1));

	const std::string	firstResponse = exchange(server, first);
	const std::string	secondResponse = exchange(server, second);

	CHECK_EQ(static_cast<std::size_t>(0),
		firstResponse.find("HTTP/1.1 200 OK\r\n"));
	CHECK(firstResponse.find("<h1>webserv</h1>") != std::string::npos);
	CHECK_EQ(static_cast<std::size_t>(0),
		secondResponse.find("HTTP/1.1 200 OK\r\n"));
	CHECK(secondResponse.find("<h1>webserv</h1>") != std::string::npos);
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, rejects_a_second_instance_on_a_taken_port)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		first(config);

	first.open();
	Server	second(config);

	CHECK_THROWS(second.open(), Error);
}

TEST(server, accepts_a_hundred_idle_connections)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		clients[100];

	server.open();
	for (std::size_t index = 0; index < 100; ++index)
	{
		connectToLoopback(port, clients[index]);
	}
	for (int step = 0; step < 200 && server.clientCount() < 100; ++step)
	{
		server.step(0);
	}
	CHECK_EQ(static_cast<std::size_t>(100), server.clientCount());

	for (std::size_t index = 0; index < 100; ++index)
	{
		clients[index].close();
	}
	for (int step = 0; step < 200 && server.clientCount() > 0; ++step)
	{
		server.step(0);
	}
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, drops_a_client_that_closes_immediately)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	server.step(0);
	CHECK_EQ(static_cast<std::size_t>(1), server.clientCount());
	client.close();
	for (int step = 0; step < 20 && server.clientCount() > 0; ++step)
	{
		server.step(0);
	}
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, expires_idle_clients_at_their_deadline)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	server.step(0, 0);
	CHECK_EQ(static_cast<std::size_t>(1), server.clientCount());
	server.step(0, Client::HEAD_TIMEOUT_MS - 1);
	CHECK_EQ(static_cast<std::size_t>(1), server.clientCount());
	server.step(0, Client::HEAD_TIMEOUT_MS);
	for (int step = 0; step < 20 && server.clientCount() > 0; ++step)
	{
		server.step(0, Client::HEAD_TIMEOUT_MS);
	}
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 408 Request Timeout"));
}

TEST(server, a_signal_stops_the_loop)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);

	server.open();
	Signals::reset();
	CHECK(::raise(SIGTERM) == 0);
	CHECK(server.stopped());
	CHECK(!server.step(0));
	Signals::reset();
}

TEST(server, stop_is_sticky)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);

	server.open();
	server.stop();
	CHECK(server.stopped());
	CHECK(!server.step(0));
}

TEST(server, owns_a_copy_of_its_configuration)
{
	const int	port = freePort();
	Server		server(Config::loadFromString("server { "
			+ listenLine(port) + " root www; }", "server-test.conf"));
	Socket		client;

	CHECK_EQ(static_cast<std::size_t>(0), server.listenerCount());
	server.open();
	CHECK_EQ(static_cast<std::size_t>(1), server.listenerCount());
	connectToLoopback(port, client);
	sendAll(client.get(), "GET / HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 200 OK"));
}

TEST(server, open_twice_throws)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);

	server.open();
	CHECK_THROWS(server.open(), Error);
}

TEST(server, an_empty_configuration_cannot_listen)
{
	const Config	empty;
	Server		server(empty);

	CHECK_THROWS(server.open(), Error);
	CHECK_EQ(static_cast<std::size_t>(0), server.listenerCount());
}

TEST(server, listener_port_is_bounds_checked)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);

	server.open();
	CHECK_THROWS(server.listenerPort(1), Error);
}

TEST(server, rejects_a_malformed_request_with_400)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "GET / HTTP/1.1\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 400 Bad Request"));
	CHECK_EQ(static_cast<std::size_t>(1),
		countOccurrences(response, "Connection: close"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, waits_for_the_whole_body_before_responding)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;
	struct pollfd	entry;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 4\r\nConnection: close\r\n\r\nab");
	drive(server);
	entry.fd = client.get();
	entry.events = POLLIN;
	entry.revents = 0;
	CHECK_EQ(0, ::poll(&entry, 1, 0));
	sendAll(client.get(), "cd");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 400 Bad Request"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, serves_pipelined_requests_on_one_connection)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "GET / HTTP/1.1\r\nHost: test\r\n\r\n"
		"GET /style.css HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(2),
		countOccurrences(response, "HTTP/1.1 200 OK"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, expect_continue_gets_an_interim_response)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Expect: 100-continue\r\nContent-Length: 4\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	interim = readAtLeast(client.get(), 25);

	CHECK_EQ(std::string("HTTP/1.1 100 Continue\r\n\r\n"),
		interim.substr(0, 25));
	sendAll(client.get(), "data");
	drive(server);
	const std::string	final = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		final.find("HTTP/1.1 400 Bad Request"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, a_malformed_multipart_post_does_not_kill_the_server)
{
	const int	port = freePort();
	const Config	config = Config::loadFromString("server { "
			+ listenLine(port) + " root www;"
			" location / { allow_methods GET HEAD POST DELETE; } }",
			"server-test.conf");
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Type: multipart/form-data\r\nContent-Length: 7\r\n"
		"Connection: close\r\n\r\ngarbage");
	drive(server);
	const std::string	bad = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		bad.find("HTTP/1.1 400 Bad Request"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());

	connectToLoopback(port, client);
	sendAll(client.get(), "GET / HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	good = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		good.find("HTTP/1.1 200 OK"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, rejects_a_body_over_the_limit_with_413)
{
	const int	port = freePort();
	const Config	config = Config::loadFromString("server { "
			+ listenLine(port) + " root www; client_max_body_size 4; }",
			"server-test.conf");
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 5\r\n\r\nhello");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 413 Content Too Large"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, expires_a_stalled_body_at_the_body_deadline)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	server.step(0, 0);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 4\r\n\r\nab");
	server.step(0, 0);
	CHECK_EQ(static_cast<std::size_t>(1), server.clientCount());
	server.step(0, Client::BODY_TIMEOUT_MS - 1);
	CHECK_EQ(static_cast<std::size_t>(1), server.clientCount());
	server.step(0, Client::BODY_TIMEOUT_MS);
	for (int step = 0; step < 20 && server.clientCount() > 0; ++step)
	{
		server.step(0, Client::BODY_TIMEOUT_MS);
	}
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 408 Request Timeout"));
}

TEST(server, head_returns_the_length_without_the_body)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;
	File		index;

	CHECK_EQ(File::OPENED, index.openRead("www/index.html"));
	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "HEAD / HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 200 OK"));
	CHECK(response.find("Content-Length: "
			+ Str::fromUnsigned(static_cast<unsigned long>(index.size())))
		!= std::string::npos);
	CHECK(response.find("<h1>webserv</h1>") == std::string::npos);
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, a_missing_path_returns_404)
{
	const int	port = freePort();
	const Config	config = singleServer(port);
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "GET /no-such-page HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 404 Not Found"));
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}

TEST(server, a_directory_redirects_then_lists)
{
	const int	port = freePort();
	const Config	config = Config::loadFromString("server { "
			+ listenLine(port) + " root www; index index.html;"
			" location / { allow_methods GET HEAD; }"
			" location /files { autoindex on; } }",
			"server-test.conf");
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "GET /files HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	redirect = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		redirect.find("HTTP/1.1 301 Moved Permanently"));
	CHECK(redirect.find("\r\nLocation: /files/\r\n") != std::string::npos);

	connectToLoopback(port, client);
	sendAll(client.get(), "GET /files/ HTTP/1.1\r\nHost: test\r\n"
		"Connection: close\r\n\r\n");
	drive(server);
	const std::string	listing = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		listing.find("HTTP/1.1 200 OK"));
	CHECK(listing.find("href=\"readme.txt\"") != std::string::npos);
	CHECK(listing.find("href=\"data.json\"") != std::string::npos);
}

TEST(server, a_disallowed_method_returns_405_with_allow)
{
	const int	port = freePort();
	const Config	config = Config::loadFromString("server { "
			+ listenLine(port) + " root www;"
			" location / { allow_methods GET; } }", "server-test.conf");
	Server		server(config);
	Socket		client;

	server.open();
	connectToLoopback(port, client);
	sendAll(client.get(), "POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 0\r\nConnection: close\r\n\r\n");
	drive(server);
	const std::string	response = readUntilEof(client.get());

	CHECK_EQ(static_cast<std::size_t>(0),
		response.find("HTTP/1.1 405 Method Not Allowed"));
	CHECK(response.find("\r\nAllow: GET\r\n") != std::string::npos);
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
}
