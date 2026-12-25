#include "test_helpers.hpp"

#include "cgi/CgiProtocol.hpp"
#include "http/Response.hpp"

#include <algorithm>

TEST(response, formats_dates)
{
	CHECK_EQ(httpDate(0), "Thu, 01 Jan 1970 00:00:00 GMT");
	CHECK_EQ(httpDate(784111777), "Sun, 06 Nov 1994 08:49:37 GMT");
	CHECK_EQ(httpDate(951827696), "Tue, 29 Feb 2000 12:34:56 GMT");
}

TEST(response, writes_the_head)
{
	Response response(200);

	response.body = "hello";
	response.addHeader("Set-Cookie", "a=1");
	response.addHeader("Set-Cookie", "b=2");

	const std::string head = response.statusLineAndHeaders(true);

	CHECK_EQ(head.find("HTTP/1.1 200 OK\r\n"), 0UL);
	CHECK(head.find("\r\nContent-Length: 5\r\n") != std::string::npos);
	CHECK(head.find("\r\nConnection: keep-alive\r\n") != std::string::npos);
	CHECK(head.find("\r\nDate: ") != std::string::npos);
	CHECK(head.find("Set-Cookie: a=1\r\nSet-Cookie: b=2\r\n") != std::string::npos);
	CHECK_EQ(head.substr(head.size() - 4), "\r\n\r\n");
	CHECK(response.statusLineAndHeaders(false).find("Connection: close") != std::string::npos);
}

TEST(response, no_content_has_no_length)
{
	CHECK_EQ(Response(204).statusLineAndHeaders(true).find("Content-Length"), std::string::npos);
	CHECK_EQ(Response(304).statusLineAndHeaders(true).find("Content-Length"), std::string::npos);
}

TEST(cgi, reads_headers_and_body)
{
	const Response response =
		parseCgiOutput("Status: 404 Gone Fishing\r\n"
					   "Content-Type: text/plain\r\nTransfer-Encoding: chunked\r\n"
					   "Date: x\r\nServer: y\r\nSet-Cookie: a\r\nSet-Cookie: b\r\n\r\nbody\n\nend");

	CHECK_EQ(response.status, 404);
	CHECK_EQ(response.headers.size(), 3UL);
	CHECK_EQ(response.body, "body\n\nend");
}

TEST(cgi, accepts_plain_newlines_and_a_declared_length)
{
	CHECK_EQ(parseCgiOutput("Content-Type: a/b\n\nhello").body, "hello");
	CHECK_EQ(parseCgiOutput("Content-Length: 2\n\nhello").body, "he");
	CHECK_EQ(parseCgiOutput("Content-Length: 9\n\nhello").body, "hello");
	CHECK_EQ(parseCgiOutput("Status: 204\n\nhello").body, "");
}

TEST(cgi, a_location_is_a_redirect)
{
	CHECK_EQ(parseCgiOutput("Location: /a\n\n").status, 302);
	CHECK_EQ(parseCgiOutput("Status: 201\nLocation: /a\n\n").status, 201);
	CHECK_EQ(parseCgiOutput("Location: /a\nStatus: 303\n\n").status, 303);
	CHECK_EQ(parseCgiOutput("Status: 200\nLocation: /a\n\n").status, 200);
}

TEST(cgi, rejects_malformed_output)
{
	CHECK_STATUS(parseCgiOutput(""), 502);
	CHECK_STATUS(parseCgiOutput("no headers at all"), 502);
	CHECK_STATUS(parseCgiOutput("no headers\n\nbody"), 502);
	CHECK_STATUS(parseCgiOutput("Content-Type: a/b\n"), 502);
	CHECK_STATUS(parseCgiOutput("Status: abc\n\n"), 502);
	CHECK_STATUS(parseCgiOutput("Status: 99\n\n"), 502);
	CHECK_STATUS(parseCgiOutput("Content-Length: x\n\n"), 502);
}

static bool contains(const std::vector<std::string> &variables, const std::string &wanted)
{
	return std::find(variables.begin(), variables.end(), wanted) != variables.end();
}

TEST(cgi, describes_the_request_in_the_environment)
{
	Request request;

	request.method = "POST";
	request.version = "HTTP/1.1";
	request.target = "/cgi/a.py?x=1";
	request.path = "/cgi/a.py";
	request.query = "x=1";
	request.body = "12345";
	request.headers["host"] = "example.com:8080";
	request.headers["content-type"] = "text/plain";
	request.headers["x-my-header"] = "v";
	request.headers["proxy"] = "http://evil";

	const std::vector<std::string> variables =
		buildCgiEnvironment(request, "www/cgi/a.py", "127.0.0.1", 8080);

	CHECK(contains(variables, "REQUEST_METHOD=POST"));
	CHECK(contains(variables, "QUERY_STRING=x=1"));
	CHECK(contains(variables, "CONTENT_LENGTH=5"));
	CHECK(contains(variables, "CONTENT_TYPE=text/plain"));
	CHECK(contains(variables, "SCRIPT_NAME=/cgi/a.py"));
	CHECK(contains(variables, "SCRIPT_FILENAME=a.py"));
	CHECK(contains(variables, "SERVER_NAME=example.com"));
	CHECK(contains(variables, "SERVER_PORT=8080"));
	CHECK(contains(variables, "REMOTE_ADDR=127.0.0.1"));
	CHECK(contains(variables, "GATEWAY_INTERFACE=CGI/1.1"));
	CHECK(contains(variables, "HTTP_X_MY_HEADER=v"));
	CHECK(!contains(variables, "HTTP_PROXY=http://evil"));
}
