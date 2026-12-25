#include "test_helpers.hpp"

#include "http/RequestParser.hpp"
#include "utils/Text.hpp"

static const std::size_t LIMIT = 100;

static Request parse(const std::string &text)
{
	RequestParser parser;
	std::string input = text;

	if (!parser.parseHead(input))
		throw std::runtime_error("the head is not complete");
	parser.applyBodyLimit(LIMIT);
	if (!parser.parseBody(input))
		throw std::runtime_error("the body is not complete");
	return parser.request();
}

static std::string get(const std::string &target)
{
	return "GET " + target + " HTTP/1.1\r\nHost: a\r\n\r\n";
}

static std::string chunked(const std::string &body)
{
	return "POST / HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n\r\n" + body;
}

TEST(parser, reads_every_part)
{
	const Request request = parse("POST /a%20b/c?x=1&y=%20 HTTP/1.1\r\n"
								  "HOST: localhost:8080\r\nContent-Length:  5 \r\n\r\nhello");

	CHECK_EQ(request.method, "POST");
	CHECK_EQ(request.target, "/a%20b/c?x=1&y=%20");
	CHECK_EQ(request.path, "/a b/c");
	CHECK_EQ(request.query, "x=1&y=%20");
	CHECK_EQ(request.header("host"), "localhost:8080");
	CHECK_EQ(request.header("missing"), "");
	CHECK_EQ(request.body, "hello");
}

TEST(parser, accepts_one_byte_at_a_time)
{
	const std::string text = chunked("5\r\nhello\r\n6;x=y\r\n world\r\n"
									 "0\r\nTrailer: 1\r\n\r\n");
	RequestParser parser;
	std::string input;
	bool complete = false;

	for (std::size_t i = 0; i < text.size(); ++i)
	{
		CHECK(!complete);
		input += text[i];
		if (!parser.isHeadComplete())
		{
			if (!parser.parseHead(input))
				continue;
			parser.applyBodyLimit(LIMIT);
		}
		complete = parser.parseBody(input);
	}
	CHECK(complete);
	CHECK_EQ(parser.request().body, "hello world");
	CHECK_EQ(input, "");
}

TEST(parser, leaves_the_next_request_in_the_input)
{
	RequestParser parser;
	std::string input = "POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 2"
						"\r\n\r\nhi" +
		get("/second");

	CHECK(parser.parseHead(input));
	parser.applyBodyLimit(LIMIT);
	CHECK(parser.parseBody(input));
	CHECK_EQ(parser.request().body, "hi");
	CHECK_EQ(input, get("/second"));
	parser.reset();
	CHECK(parser.parseHead(input));
	CHECK_EQ(parser.request().path, "/second");
	CHECK_EQ(parser.request().body, "");
}

TEST(parser, ignores_empty_lines_before_a_request)
{
	CHECK_EQ(parse("\r\n\r\n" + get("/a")).path, "/a");
}

TEST(parser, accepts_the_absolute_form)
{
	CHECK_EQ(parse(get("http://example.com/a?b")).path, "/a");
	CHECK_EQ(parse(get("http://example.com/a?b")).target, "/a?b");
	CHECK_EQ(parse(get("http://example.com")).path, "/");
}

TEST(parser, rejects_bad_request_lines)
{
	CHECK_STATUS(parse("GET\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET /\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET  / HTTP/1.1\r\nHost: a\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET / HTTP/1.1 \r\nHost: a\r\n\r\n"), 400);
	CHECK_STATUS(parse(" / HTTP/1.1\r\nHost: a\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET / FTP/1.1\r\nHost: a\r\n\r\n"), 400);
	CHECK_STATUS(parse(get("no-slash")), 400);
	CHECK_STATUS(parse(get("*")), 400);
}

TEST(parser, rejects_unknown_methods_and_versions)
{
	CHECK_STATUS(parse("BREW / HTTP/1.1\r\nHost: a\r\n\r\n"), 501);
	CHECK_STATUS(parse("get / HTTP/1.1\r\nHost: a\r\n\r\n"), 501);
	CHECK_STATUS(parse("GET / HTTP/2.0\r\nHost: a\r\n\r\n"), 505);
}

TEST(parser, never_leaves_the_root)
{
	CHECK_STATUS(parse(get("/../etc/passwd")), 400);
	CHECK_STATUS(parse(get("/a/%2e%2e/%2E./b")), 400);
	CHECK_STATUS(parse(get("/a%2f..%2fb")), 400);
	CHECK_STATUS(parse(get("/a%00.txt")), 400);
	CHECK_STATUS(parse(get("/a%0d%0ab")), 400);
	CHECK_STATUS(parse(get("/a%4")), 400);
}

TEST(parser, host_rules)
{
	CHECK_STATUS(parse("GET / HTTP/1.1\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET / HTTP/1.1\r\nHost: a\r\nhost: a\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET / HTTP/1.1\r\nHost: a b\r\n\r\n"), 400);
	CHECK_STATUS(parse("GET / HTTP/1.1\r\nHost: a/b\r\n\r\n"), 400);
	CHECK_EQ(parse("GET / HTTP/1.1\r\nHost:\r\n\r\n").header("host"), "");
	CHECK_EQ(parse("GET / HTTP/1.0\r\n\r\n").path, "/");
}

TEST(parser, rejects_bad_headers)
{
	const std::string start = "GET / HTTP/1.1\r\nHost: a\r\n";

	CHECK_STATUS(parse(start + "no colon\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + ": empty\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + "A : space\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + "A: 1\r\n folded\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + "A: 1\n2\r\n\r\n"), 400);
}

TEST(parser, joins_repeated_headers)
{
	const Request request = parse("GET / HTTP/1.1\r\nHost: a\r\n"
								  "Accept: x\r\nAccept: y\r\nCookie: a=1\r\nCookie: b=2\r\n\r\n");

	CHECK_EQ(request.header("accept"), "x, y");
	CHECK_EQ(request.header("cookie"), "a=1; b=2");
}

TEST(parser, limits_the_head)
{
	RequestParser first;
	RequestParser second;
	std::string line = "GET /" + std::string(17000, 'a');
	std::string headers = "GET / HTTP/1.1\r\nA: " + std::string(17000, 'a');

	CHECK_STATUS(first.parseHead(line), 414);
	CHECK_STATUS(second.parseHead(headers), 431);
}

TEST(parser, body_length_rules)
{
	const std::string start = "POST / HTTP/1.1\r\nHost: a\r\n";

	CHECK_EQ(parse(start + "\r\n").body, "");
	CHECK_EQ(parse(start + "Content-Length: 0\r\n\r\n").body, "");
	CHECK_STATUS(parse(start + "Content-Length: -1\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + "Content-Length: 1x\r\n\r\n"), 400);
	CHECK_STATUS(parse(start + "Content-Length:\r\n\r\n"), 400);
	CHECK_STATUS(parse(start +
					 "Content-Length: 1\r\nContent-Length: 2\r\n"
					 "\r\n"),
		400);
	CHECK_STATUS(parse(start +
					 "Content-Length: 1\r\n"
					 "Transfer-Encoding: chunked\r\n\r\n"),
		400);
	CHECK_STATUS(parse(start + "Transfer-Encoding: gzip\r\n\r\n"), 501);
}

TEST(parser, body_size_limit)
{
	const std::string start = "POST / HTTP/1.1\r\nHost: a\r\nContent-Length: ";
	const std::string hundred(LIMIT, 'x');

	CHECK_EQ(parse(start + "100\r\n\r\n" + hundred).body, hundred);
	CHECK_STATUS(parse(start + "101\r\n\r\n"), 413);
	CHECK_EQ(parse(chunked("64\r\n" + hundred + "\r\n0\r\n\r\n")).body, hundred);
	CHECK_STATUS(parse(chunked("65\r\n")), 413);
	CHECK_STATUS(parse(chunked("64\r\n" + hundred + "\r\n1\r\n")), 413);
	CHECK_STATUS(parse(chunked("ffffffffffffffff\r\n")), 413);
}

TEST(parser, rejects_bad_chunks)
{
	CHECK_STATUS(parse(chunked("zz\r\n")), 400);
	CHECK_STATUS(parse(chunked("\r\n")), 400);
	CHECK_STATUS(parse(chunked("-1\r\n")), 400);
	CHECK_STATUS(parse(chunked("2\r\nabc\r\n")), 400);
	CHECK_STATUS(parse(chunked(std::string(2000, '1'))), 400);
}

TEST(parser, keep_alive_rules)
{
	const std::string one = "GET / HTTP/1.1\r\nHost: a\r\n";
	const std::string zero = "GET / HTTP/1.0\r\n";

	CHECK(parse(one + "\r\n").wantsKeepAlive());
	CHECK(!parse(one + "Connection: Close\r\n\r\n").wantsKeepAlive());
	CHECK(!parse(one + "Connection: x, close\r\n\r\n").wantsKeepAlive());
	CHECK(!parse(zero + "\r\n").wantsKeepAlive());
	CHECK(parse(zero + "Connection: Keep-Alive\r\n\r\n").wantsKeepAlive());
}
