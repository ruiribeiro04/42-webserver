#include "test_framework.hpp"
#include "Error.hpp"
#include "Listen.hpp"
#include "Listener.hpp"
#include "Socket.hpp"
#include "support/TestSocket.hpp"

# include <cstddef>
# include <string>

# include <unistd.h>

TEST(listener, default_is_closed)
{
	const Listener	listener;

	CHECK(!listener.valid());
	CHECK_EQ(-1, listener.fd());
	CHECK_EQ(0, listener.port());
	CHECK_EQ(std::string("0.0.0.0"), listener.address().host());
}

TEST(listener, binds_an_ephemeral_port)
{
	Listener	listener(Listen("127.0.0.1", 0));

	CHECK(listener.valid());
	CHECK(listener.fd() >= 0);
	CHECK(listener.port() > 0);
	CHECK_EQ(0, listener.address().port());
	CHECK_EQ(std::string("127.0.0.1"), listener.address().host());
}

TEST(listener, accept_returns_an_invalid_socket_when_idle)
{
	Listener	listener(Listen("127.0.0.1", 0));
	Socket		accepted;
	std::string	peerHost;
	int			peerPort = 0;

	listener.accept(accepted, peerHost, peerPort);
	CHECK(!accepted.valid());
	CHECK(peerHost.empty());
	CHECK_EQ(0, peerPort);
}

TEST(listener, accepts_a_client_and_reports_its_peer)
{
	Listener	listener(Listen("127.0.0.1", 0));
	Socket		client;
	Socket		accepted;
	std::string	peerHost;
	int			peerPort = 0;
	char		buffer[8];

	connectToLoopback(listener.port(), client);
	listener.accept(accepted, peerHost, peerPort);
	CHECK(accepted.valid());
	CHECK_EQ(std::string("127.0.0.1"), peerHost);
	CHECK(peerPort > 0);

	sendAll(client.get(), "ping");
	CHECK_EQ(static_cast<ssize_t>(4), ::read(accepted.get(), buffer, 4));
	CHECK_EQ(std::string("ping"), std::string(buffer, 4));
	sendAll(accepted.get(), "pong");
	CHECK_EQ(static_cast<ssize_t>(4), ::read(client.get(), buffer, 4));
	CHECK_EQ(std::string("pong"), std::string(buffer, 4));
}

TEST(listener, a_second_listener_on_the_same_port_fails)
{
	Listener	first(Listen("127.0.0.1", 0));

	CHECK_THROWS(Listener(Listen("127.0.0.1", first.port())), Error);
}

TEST(listener, binding_an_unassigned_address_fails)
{
	CHECK_THROWS(Listener(Listen("192.0.2.1", 8080)), Error);
}

TEST(listener, closing_releases_the_port)
{
	Listener	first(Listen("127.0.0.1", 0));
	const int	port = first.port();

	first.close();
	CHECK(!first.valid());
	CHECK_EQ(0, first.port());

	Listener	second(Listen("127.0.0.1", port));

	CHECK(second.valid());
	CHECK_EQ(port, second.port());
}

TEST(listener, accept_on_a_closed_listener_does_nothing)
{
	Listener	listener(Listen("127.0.0.1", 0));
	Socket		accepted;
	std::string	peerHost;
	int			peerPort = 0;

	listener.close();
	listener.accept(accepted, peerHost, peerPort);
	CHECK(!accepted.valid());
}
