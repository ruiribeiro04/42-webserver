#include "test_framework.hpp"
#include "Buffer.hpp"
#include "Error.hpp"
#include "HttpError.hpp"
#include "HttpMethod.hpp"
#include "HttpStatus.hpp"
#include "RequestParser.hpp"
#include "Str.hpp"

# include <cstddef>
# include <string>

static const unsigned long	DEFAULT_LIMIT = 1024UL;

// 0 means "no error, just incomplete": the parser is incremental, so that is a
// valid outcome and never a failure.
static unsigned	statusOf(const std::string &raw, unsigned long limit)
{
	Buffer			input;
	RequestParser	parser;

	input.append(raw);
	try
	{
		if (!parser.consumeHead(input))
		{
			return (0);
		}
		parser.setBodyLimit(limit);
		if (!parser.consumeBody(input))
		{
			return (0);
		}
	}
	catch (const HttpError &error)
	{
		return (error.status());
	}
	return (HttpStatus::HTTP_OK);
}

static void	expectStatus(unsigned expected, const std::string &raw,
	unsigned long limit)
{
	const unsigned	actual = statusOf(raw, limit);

	if (actual != expected)
	{
		testFailAt("expected status "
			+ Str::fromUnsigned(static_cast<unsigned long>(expected))
			+ ", got "
			+ Str::fromUnsigned(static_cast<unsigned long>(actual)),
			__FILE__, __LINE__);
	}
}

static void	expectStatus(unsigned expected, const std::string &raw)
{
	expectStatus(expected, raw, DEFAULT_LIMIT);
}

static Request	parse(const std::string &raw, unsigned long limit)
{
	Buffer			input;
	RequestParser	parser;

	input.append(raw);
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(limit);
	CHECK(parser.consumeBody(input));
	CHECK(parser.complete());
	return (parser.request());
}

static Request	parse(const std::string &raw)
{
	return (parse(raw, DEFAULT_LIMIT));
}

static std::string	manyHeaders(std::size_t count)
{
	std::string	head("GET / HTTP/1.1\r\nHost: test\r\n");

	for (std::size_t index = 0; index < count; ++index)
	{
		head += "X-Pad: 1\r\n";
	}
	head += "\r\n";
	return (head);
}

TEST(request_parser, constants_are_the_documented_limits)
{
	CHECK_EQ(static_cast<std::size_t>(8U * 1024U),
		RequestParser::MAX_REQUEST_LINE);
	CHECK_EQ(static_cast<std::size_t>(16U * 1024U),
		RequestParser::MAX_HEAD_SIZE);
	CHECK_EQ(static_cast<std::size_t>(100), RequestParser::MAX_HEADER_COUNT);
	CHECK_EQ(static_cast<unsigned long>(1024U * 1024U),
		RequestParser::DEFAULT_BODY_LIMIT);
}

TEST(request_parser, parses_a_minimal_http_1_1_request)
{
	const Request	request = parse(
			"GET / HTTP/1.1\r\nHost: example.com\r\n\r\n");

	CHECK_EQ(std::string("GET"), request.method());
	CHECK_EQ(HttpMethod::GET, request.methodMask());
	CHECK_EQ(std::string("/"), request.target());
	CHECK_EQ(std::string("/"), request.uri().path());
	CHECK_EQ(std::string("example.com"), request.host());
	CHECK_EQ(1, request.majorVersion());
	CHECK_EQ(1, request.minorVersion());
	CHECK_EQ(static_cast<std::size_t>(1), request.headers().size());
	CHECK(!request.hasBody());
	CHECK(request.keepAlive());
	CHECK(!request.expectsContinue());
}

TEST(request_parser, splits_query_and_keeps_the_trailing_slash)
{
	const Request	request = parse(
			"GET /docs/?q=a%20b HTTP/1.1\r\nHost: test\r\n\r\n");

	CHECK_EQ(std::string("/docs/?q=a%20b"), request.target());
	CHECK_EQ(std::string("/docs/"), request.uri().path());
	CHECK_EQ(std::string("q=a%20b"), request.uri().query());
	CHECK(request.uri().endsWithSlash());
}

TEST(request_parser, decodes_percent_escapes_in_the_path)
{
	const Request	request = parse(
			"GET /a%20b/c%2Ed HTTP/1.1\r\nHost: test\r\n\r\n");

	CHECK_EQ(std::string("/a b/c.d"), request.uri().path());
	CHECK_EQ(static_cast<std::size_t>(2), request.uri().segments().size());
}

TEST(request_parser, absolute_form_fills_the_host)
{
	const Request	request = parse(
			"GET http://example.com/a?b=1 HTTP/1.1\r\n\r\n");

	CHECK_EQ(std::string("http://example.com/a?b=1"), request.target());
	CHECK_EQ(std::string("/a"), request.uri().path());
	CHECK_EQ(std::string("example.com"), request.host());
}

TEST(request_parser, https_absolute_form_is_accepted)
{
	const Request	request = parse(
			"GET https://Example.COM:8443/x HTTP/1.1\r\n\r\n");

	CHECK_EQ(std::string("example.com:8443"), request.host());
	CHECK_EQ(std::string("/x"), request.uri().path());
}

TEST(request_parser, absolute_form_must_match_the_host_field)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET http://example.com/ HTTP/1.1\r\nHost: other.com\r\n\r\n");
	expectStatus(HttpStatus::HTTP_OK,
		"GET http://example.com/ HTTP/1.1\r\n"
		"Host: EXAMPLE.com\r\n\r\n");
}

TEST(request_parser, http_1_0_needs_no_host)
{
	const Request	request = parse("GET / HTTP/1.0\r\n\r\n");

	CHECK_EQ(std::string(""), request.host());
	CHECK_EQ(1, request.majorVersion());
	CHECK_EQ(0, request.minorVersion());
	CHECK(!request.keepAlive());
}

TEST(request_parser, http_1_0_honours_the_keep_alive_token)
{
	const Request	request = parse(
			"GET / HTTP/1.0\r\nConnection: Keep-Alive\r\n\r\n");

	CHECK(request.keepAlive());
}

TEST(request_parser, connection_close_turns_keep_alive_off)
{
	const Request	request = parse(
			"GET / HTTP/1.1\r\nHost: test\r\nConnection: close\r\n\r\n");

	CHECK(!request.keepAlive());
}

TEST(request_parser, close_wins_over_keep_alive_in_a_token_list)
{
	const Request	request = parse(
			"GET / HTTP/1.1\r\nHost: test\r\n"
			"Connection: keep-alive, CLOSE\r\n\r\n");

	CHECK(!request.keepAlive());
}

TEST(request_parser, header_names_are_case_insensitive)
{
	const Request	request = parse(
			"GET / HTTP/1.1\r\nhOsT: test\r\nx-tAg: one\r\n\r\n");

	CHECK_EQ(std::string("test"), request.host());
	CHECK(request.headers().has("X-Tag"));
	CHECK_EQ(static_cast<std::size_t>(2), request.headers().size());
}

TEST(request_parser, header_values_are_trimmed_of_optional_whitespace)
{
	const Request	request = parse(
			"GET / HTTP/1.1\r\nHost: \t test \t\r\n\r\n");

	CHECK_EQ(std::string("test"), request.host());
}

TEST(request_parser, duplicate_host_is_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n");
}

TEST(request_parser, host_is_mandatory_on_http_1_1)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST, "GET / HTTP/1.1\r\n\r\n");
}

TEST(request_parser, invalid_host_characters_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost: exa mple\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost: example.com/evil\r\n\r\n");
}

TEST(request_parser, expect_continue_is_recorded)
{
	const Request	request = parse(
			"POST / HTTP/1.1\r\nHost: test\r\n"
			"Expect: 100-Continue\r\nContent-Length: 1\r\n\r\nx");

	CHECK(request.expectsContinue());
	CHECK_EQ(std::string("x"), request.body());
}

TEST(request_parser, another_expectation_is_not_implemented)
{
	expectStatus(HttpStatus::HTTP_NOT_IMPLEMENTED,
		"POST / HTTP/1.1\r\nHost: test\r\nExpect: something\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nExpect: a\r\n"
		"Expect: b\r\n\r\n");
}

TEST(request_parser, every_supported_method_has_its_mask)
{
	CHECK_EQ(HttpMethod::HEAD, parse("HEAD / HTTP/1.1\r\nHost: t\r\n\r\n")
		.methodMask());
	CHECK_EQ(HttpMethod::POST, parse("POST / HTTP/1.1\r\nHost: t\r\n\r\n")
		.methodMask());
	CHECK_EQ(HttpMethod::PUT, parse("PUT / HTTP/1.1\r\nHost: t\r\n\r\n")
		.methodMask());
	CHECK_EQ(HttpMethod::DELETE, parse("DELETE / HTTP/1.1\r\nHost: t\r\n\r\n")
		.methodMask());
	CHECK_EQ(HttpMethod::OPTIONS, parse("OPTIONS / HTTP/1.1\r\n"
			"Host: t\r\n\r\n").methodMask());
	CHECK_EQ(HttpMethod::PATCH, parse("PATCH / HTTP/1.1\r\nHost: t\r\n\r\n")
		.methodMask());
}

TEST(request_parser, unknown_methods_are_not_implemented)
{
	expectStatus(HttpStatus::HTTP_NOT_IMPLEMENTED,
		"BREW / HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_NOT_IMPLEMENTED,
		"get / HTTP/1.1\r\nHost: test\r\n\r\n");
}

TEST(request_parser, malformed_request_lines_are_bad_requests)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST, "GET /\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1 extra\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET  / HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"G@T / HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET\r\nHost: test\r\n\r\n");
}

TEST(request_parser, oversized_tokens_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ01234567 / HTTP/1.1\r\n"
		"Host: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_URI_TOO_LONG,
		"GET /" + std::string(9000, 'a') + " HTTP/1.1\r\nHost: t\r\n\r\n");
}

TEST(request_parser, unsupported_target_forms_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET ftp://example.com/ HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET http://example.com HTTP/1.1\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET * HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET example.com/ HTTP/1.1\r\nHost: test\r\n\r\n");
}

TEST(request_parser, unsafe_targets_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET /a%zz HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET /a%2fb HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET /.. HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET /a/../b HTTP/1.1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		std::string("GET /a\001b HTTP/1.1\r\nHost: test\r\n\r\n"));
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET /a#frag HTTP/1.1\r\nHost: test\r\n\r\n");
}

TEST(request_parser, unsupported_versions_are_rejected)
{
	expectStatus(HttpStatus::HTTP_VERSION_NOT_SUPPORTED,
		"GET / HTTP/2.0\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_VERSION_NOT_SUPPORTED,
		"GET / HTTP/1.2\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_VERSION_NOT_SUPPORTED,
		"GET / HTTP/0.9\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1x\r\nHost: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / http/1.1\r\nHost: test\r\n\r\n");
}

TEST(request_parser, obfuscated_header_lines_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost: test\r\n folded\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\n: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nHost : test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"GET / HTTP/1.1\r\nBad@Name: test\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		std::string("GET / HTTP/1.1\r\nHost: a\001b\r\n\r\n"));
}

TEST(request_parser, the_header_count_is_capped)
{
	expectStatus(HttpStatus::HTTP_OK, manyHeaders(99));
	expectStatus(HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
		manyHeaders(100));
}

TEST(request_parser, the_total_head_size_is_capped)
{
	std::string	raw("GET / HTTP/1.1\r\nHost: test\r\nX-Pad: ");

	raw += std::string(16400, 'a');
	raw += "\r\n\r\n";
	expectStatus(HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE, raw);
}

TEST(request_parser, a_header_line_between_8k_and_16k_is_accepted)
{
	std::string	raw("GET / HTTP/1.1\r\nHost: test\r\nX-Pad: ");

	raw += std::string(9000, 'a');
	raw += "\r\n\r\n";
	expectStatus(HttpStatus::HTTP_OK, raw);
}

TEST(request_parser, content_length_body_is_collected)
{
	const Request	request = parse("POST /submit HTTP/1.1\r\nHost: test\r\n"
			"Content-Length: 7\r\n\r\npayload");

	CHECK_EQ(std::string("payload"), request.body());
	CHECK(request.hasBody());
	CHECK(request.keepAlive());
}

TEST(request_parser, bodies_may_contain_nul_bytes)
{
	std::string	raw("POST / HTTP/1.1\r\nHost: test\r\n"
			"Content-Length: 3\r\n\r\na");

	raw += '\0';
	raw += 'b';
	const Request	request = parse(raw);

	CHECK_EQ(static_cast<std::size_t>(3), request.body().size());
	CHECK_EQ(std::string("a\0b", 3), request.body());
}

TEST(request_parser, a_zero_content_length_completes_the_request)
{
	const Request	request = parse("POST / HTTP/1.1\r\nHost: test\r\n"
			"Content-Length: 0\r\n\r\n");

	CHECK(!request.hasBody());
	CHECK_EQ(std::string(""), request.body());
}

TEST(request_parser, invalid_content_lengths_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: abc\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: +1\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 18446744073709551616\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: 1\r\n"
		"Content-Length: 1\r\n\r\n");
}

TEST(request_parser, framing_headers_must_agree)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: 1\r\n"
		"Transfer-Encoding: chunked\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n"
		"Transfer-Encoding: chunked\r\n\r\n");
	expectStatus(HttpStatus::HTTP_NOT_IMPLEMENTED,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: gzip\r\n\r\n");
}

TEST(request_parser, the_body_limit_is_enforced_for_content_length)
{
	expectStatus(HttpStatus::HTTP_CONTENT_TOO_LARGE,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: 5\r\n\r\n"
		"hello", 4UL);
	expectStatus(HttpStatus::HTTP_OK,
		"POST / HTTP/1.1\r\nHost: test\r\nContent-Length: 5\r\n\r\n"
		"hello", 5UL);
}

TEST(request_parser, a_partial_body_is_incomplete_then_completes)
{
	Buffer			input;
	RequestParser	parser;

	input.append("POST / HTTP/1.1\r\nHost: test\r\n"
		"Content-Length: 5\r\n\r\nhel");
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(DEFAULT_LIMIT);
	CHECK(parser.headComplete());
	CHECK(!parser.complete());
	CHECK(!parser.consumeBody(input));
	input.append("lo");
	CHECK(parser.consumeBody(input));
	CHECK(parser.complete());
	CHECK_EQ(std::string("hello"), parser.request().body());
}

TEST(request_parser, a_partial_head_is_incomplete_then_completes)
{
	Buffer			input;
	RequestParser	parser;

	input.append("GET / HTTP/1.1\r\nHost: te");
	CHECK(!parser.consumeHead(input));
	CHECK(!parser.headComplete());
	CHECK(!parser.complete());
	input.append("st\r\n\r\n");
	CHECK(parser.consumeHead(input));
	CHECK(parser.headComplete());
	CHECK(parser.complete());
	CHECK_EQ(std::string("test"), parser.request().host());
}

TEST(request_parser, decodes_a_single_chunk)
{
	const Request	request = parse("POST /up HTTP/1.1\r\nHost: test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n"
			"5\r\nhello\r\n0\r\n\r\n");

	CHECK_EQ(std::string("hello"), request.body());
	CHECK(request.hasBody());
}

TEST(request_parser, decodes_several_chunks_with_extensions)
{
	const Request	request = parse("POST /up HTTP/1.1\r\nHost: test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n"
			"5;name=value\r\nhello\r\n6\r\n world\r\n0\r\n\r\n");

	CHECK_EQ(std::string("hello world"), request.body());
}

TEST(request_parser, trailers_are_consumed_and_ignored)
{
	const Request	request = parse("POST /up HTTP/1.1\r\nHost: test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n"
			"5\r\nhello\r\n0\r\nX-Sum: 1\r\nX-Tag: 2\r\n\r\n");

	CHECK_EQ(std::string("hello"), request.body());
}

TEST(request_parser, a_chunked_request_may_be_empty)
{
	const Request	request = parse("POST /up HTTP/1.1\r\nHost: test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n0\r\n\r\n");

	CHECK(!request.hasBody());
}

TEST(request_parser, chunked_framing_errors_are_rejected)
{
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"zz\r\nhello\r\n0\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"10000000000000000\r\nhello\r\n0\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"5\r\nhelloXX0\r\n\r\n");
	expectStatus(HttpStatus::HTTP_BAD_REQUEST,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"0\r\n folded\r\n\r\n");
}

TEST(request_parser, the_body_limit_is_enforced_for_chunked)
{
	expectStatus(HttpStatus::HTTP_CONTENT_TOO_LARGE,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"5\r\nhello\r\n0\r\n\r\n", 4UL);
	expectStatus(HttpStatus::HTTP_OK,
		"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
		"5\r\nhello\r\n0\r\n\r\n", 5UL);
}

TEST(request_parser, a_partial_chunk_is_incomplete_then_completes)
{
	Buffer			input;
	RequestParser	parser;

	input.append("POST / HTTP/1.1\r\nHost: test\r\n"
		"Transfer-Encoding: chunked\r\n\r\n5\r\nhel");
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(DEFAULT_LIMIT);
	CHECK(!parser.consumeBody(input));
	input.append("lo\r\n0\r\n\r\n");
	CHECK(parser.consumeBody(input));
	CHECK(parser.complete());
	CHECK_EQ(std::string("hello"), parser.request().body());
}

TEST(request_parser, pipelined_bytes_stay_in_the_buffer)
{
	Buffer			input;
	RequestParser	parser;

	input.append("GET /one HTTP/1.1\r\nHost: test\r\n\r\n"
		"GET /two HTTP/1.1\r\nHost: test\r\n\r\n");
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(DEFAULT_LIMIT);
	CHECK(parser.consumeBody(input));
	CHECK(parser.complete());
	CHECK_EQ(std::string("/one"), parser.request().uri().path());
	CHECK_EQ(std::string("GET /two HTTP/1.1\r\nHost: test\r\n\r\n"),
		input.toString());
}

TEST(request_parser, one_byte_at_a_time_still_parses)
{
	const std::string	raw("POST /up HTTP/1.1\r\nHost: test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n"
			"5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n");
	Buffer				input;
	RequestParser		parser;

	for (std::size_t index = 0; index < raw.size(); ++index)
	{
		input.append(raw[index]);
		if (!parser.headComplete())
		{
			parser.consumeHead(input);
		}
		if (parser.headComplete() && !parser.complete())
		{
			parser.consumeBody(input);
		}
	}
	CHECK(parser.complete());
	CHECK_EQ(std::string("hello world"), parser.request().body());
	CHECK(input.empty());
}

TEST(request_parser, request_and_consume_body_require_a_complete_head)
{
	RequestParser	parser;
	Buffer			input;

	CHECK_THROWS(parser.request(), Error);
	CHECK_THROWS(parser.consumeBody(input), Error);
	CHECK_EQ(static_cast<unsigned long>(RequestParser::DEFAULT_BODY_LIMIT),
		parser.bodyLimit());
}

TEST(request_parser, reset_returns_the_parser_to_its_pristine_state)
{
	Buffer			input;
	RequestParser	parser;

	input.append("POST /a HTTP/1.1\r\nHost: one\r\n"
		"Content-Length: 1\r\n\r\nx");
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(1UL);
	CHECK(parser.consumeBody(input));
	CHECK(parser.complete());
	parser.reset();
	CHECK(!parser.headComplete());
	CHECK(!parser.complete());
	CHECK_EQ(static_cast<unsigned long>(RequestParser::DEFAULT_BODY_LIMIT),
		parser.bodyLimit());
	CHECK_EQ(std::string(""), parser.method());
	CHECK_EQ(std::string(""), parser.host());
	CHECK(parser.headers().empty());

	input.append("GET /b HTTP/1.1\r\nHost: two\r\n\r\n");
	CHECK(parser.consumeHead(input));
	parser.setBodyLimit(DEFAULT_LIMIT);
	CHECK(parser.consumeBody(input));
	CHECK_EQ(std::string("/b"), parser.request().uri().path());
	CHECK_EQ(std::string("two"), parser.host());
}

TEST(request_parser, accessors_report_the_head_before_the_body_arrives)
{
	Buffer			input;
	RequestParser	parser;

	input.append("POST /x?y=1 HTTP/1.1\r\nHost: Test\r\n"
		"Content-Length: 4\r\n\r\nab");
	CHECK(parser.consumeHead(input));
	CHECK_EQ(std::string("POST"), parser.method());
	CHECK_EQ(HttpMethod::POST, parser.methodMask());
	CHECK_EQ(std::string("/x?y=1"), parser.target());
	CHECK_EQ(std::string("/x"), parser.uri().path());
	CHECK_EQ(std::string("test"), parser.host());
	CHECK_EQ(static_cast<unsigned long>(4), parser.contentLength());
	CHECK(!parser.chunked());
	CHECK(!parser.complete());
	CHECK_EQ(static_cast<std::size_t>(2), parser.headers().size());
}

struct StatusCase
{
	const char	*request;
	unsigned	status;
};

TEST(request_parser, malformed_corpus_has_the_expected_statuses)
{
	static const StatusCase	CASES[] =
	{
		{" / HTTP/1.1\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost:\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost: t\r\nContent-Length: -1\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost: t\r\nContent-Length: 1 2\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost: t\r\nContent-Length:\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"POST / HTTP/1.1\r\nHost: t\r\nTransfer-Encoding:\r\n\r\n",
			HttpStatus::HTTP_NOT_IMPLEMENTED},
		{"GET / HTTP/1.1\r\nHost: t\r\n"
			"Transfer-Encoding: chunked, gzip\r\n\r\n",
			HttpStatus::HTTP_NOT_IMPLEMENTED},
		{"GET /a% HTTP/1.1\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET /a%4 HTTP/1.1\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost: t\r\nBad Name: x\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET\t/\tHTTP/1.1\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.10\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_VERSION_NOT_SUPPORTED},
		{"GET / HTTP/10.1\r\nHost: t\r\n\r\n",
			HttpStatus::HTTP_VERSION_NOT_SUPPORTED},
		{"GET http://user@example.com/ HTTP/1.1\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET http:///path HTTP/1.1\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"POST / HTTP/1.1\r\nHost: t\r\nTransfer-Encoding: chunked\r\n\r\n"
			"-1\r\nhello\r\n0\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"POST / HTTP/1.1\r\nHost: t\r\nTransfer-Encoding: chunked\r\n\r\n"
			"5\r\nhello0\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"POST / HTTP/1.1\r\nHost: t\r\nTransfer-Encoding: chunked\r\n\r\n"
			"0\r\nBadTrailer\r\n\r\n",
			HttpStatus::HTTP_BAD_REQUEST},
		{"GET / HTTP/1.1\r\nHost: t\r\nX-A: 1\r\nX-B: 2\r\n\r\n",
			HttpStatus::HTTP_OK},
		{"GET / HTTP/1.1\r\nHost: example.com:8080\r\n\r\n",
			HttpStatus::HTTP_OK},
		{"GET / HTTP/1.1\r\nHost: [::1]\r\n\r\n",
			HttpStatus::HTTP_OK},
		{"GET HTTP://Example.COM/Path HTTP/1.1\r\n\r\n",
			HttpStatus::HTTP_OK}
	};

	for (std::size_t index = 0;
		index < sizeof(CASES) / sizeof(CASES[0]); ++index)
	{
		const unsigned	actual = statusOf(CASES[index].request,
				DEFAULT_LIMIT);

		if (actual != CASES[index].status)
		{
			testFailAt("corpus case "
				+ Str::fromUnsigned(static_cast<unsigned long>(index))
				+ ": expected status "
				+ Str::fromUnsigned(static_cast<unsigned long>(
						CASES[index].status))
				+ ", got "
				+ Str::fromUnsigned(static_cast<unsigned long>(actual)),
				__FILE__, __LINE__);
		}
	}
}
