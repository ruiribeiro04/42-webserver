#include "test_framework.hpp"
#include "http/PercentCodec.hpp"
#include "http/UriError.hpp"

#include <string>

namespace http = webserv::http;

TEST(percent, decodes_valid_sequences)
{
	CHECK_EQ(std::string("A"), http::PercentCodec::decode("%41"));
	CHECK_EQ(std::string("/"), http::PercentCodec::decode("%2f"));
	CHECK_EQ(std::string("/"), http::PercentCodec::decode("%2F"));
	CHECK_EQ(std::string("a b"), http::PercentCodec::decode("a%20b"));
	CHECK_EQ(std::string("~"), http::PercentCodec::decode("%7E"));
	CHECK_EQ(std::string("\xC3\xA9"), http::PercentCodec::decode("%C3%A9"));
	CHECK_EQ(std::string("aB"), http::PercentCodec::decode("%61%42"));
}

TEST(percent, keeps_literal_characters)
{
	CHECK_EQ(std::string("plain"), http::PercentCodec::decode("plain"));
	CHECK_EQ(std::string("a+b"), http::PercentCodec::decode("a+b"));
	CHECK_EQ(std::string("a+b"), http::PercentCodec::decodeQueryComponent("a%2Bb"));
	CHECK_EQ(std::string(""), http::PercentCodec::decode(""));
}

TEST(percent, query_decoding_turns_plus_into_space)
{
	CHECK_EQ(std::string("a b"), http::PercentCodec::decodeQueryComponent("a+b"));
	CHECK_EQ(std::string("a b c"), http::PercentCodec::decodeQueryComponent("a+b+c"));
	CHECK_EQ(std::string(" "), http::PercentCodec::decodeQueryComponent("%20"));
}

TEST(percent, rejects_malformed_sequences)
{
	CHECK_THROWS(http::PercentCodec::decode("%"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decode("%4"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decode("%G1"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decode("%1G"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decode("a%"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decode("a%4"), http::UriError);
	CHECK_THROWS(http::PercentCodec::decodeQueryComponent("%%41"), http::UriError);
}

TEST(percent, decodes_nul_byte)
{
	const std::string	decoded = http::PercentCodec::decode("%00");

	CHECK_EQ(static_cast<std::size_t>(1), decoded.size());
	CHECK_EQ(static_cast<unsigned int>(0),
		static_cast<unsigned int>(static_cast<unsigned char>(decoded[0])));
}

TEST(percent, rejects_control_characters_after_decoding)
{
	CHECK_THROWS(http::PercentCodec::ensureNoControlCharacters(std::string("\0", 1)),
		http::UriError);
	CHECK_THROWS(http::PercentCodec::ensureNoControlCharacters("\x1F"), http::UriError);
	CHECK_THROWS(http::PercentCodec::ensureNoControlCharacters("\x7F"), http::UriError);
	CHECK_THROWS(http::PercentCodec::ensureNoControlCharacters("\n"), http::UriError);
}

TEST(percent, accepts_printable_and_high_bytes)
{
	// No throw expected: a thrown UriError fails the test as an unexpected
	// exception.
	http::PercentCodec::ensureNoControlCharacters("printable ~");
	http::PercentCodec::ensureNoControlCharacters("\xC3\xA9");
	http::PercentCodec::ensureNoControlCharacters("");
}
