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
	sendAll(client.get(), "GET / HTTP/1.1\r\nHost: test\r\n\r\n");
	for (int step = 0; step < 50; ++step)
	{
		server.step(0);
	}
	return (readUntilEof(client.get()));
}

TEST(server, serves_a_placeholder_response_on_two_ports)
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

	CHECK(firstResponse.find("HTTP/1.1 200 OK\r\n") == 0);
	CHECK(firstResponse.find("webserv placeholder") != std::string::npos);
	CHECK(secondResponse.find("HTTP/1.1 200 OK\r\n") == 0);
	CHECK(secondResponse.find("webserv placeholder") != std::string::npos);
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
	CHECK_EQ(static_cast<std::size_t>(0), server.clientCount());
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
