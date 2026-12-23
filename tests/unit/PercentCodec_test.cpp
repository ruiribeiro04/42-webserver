#include "test_framework.hpp"
#include "PercentCodec.hpp"
#include "UriError.hpp"

#include <string>

TEST(percent, decodes_valid_sequences)
{
	CHECK_EQ(std::string("A"), PercentCodec::decode("%41"));
	CHECK_EQ(std::string("/"), PercentCodec::decode("%2f"));
	CHECK_EQ(std::string("/"), PercentCodec::decode("%2F"));
	CHECK_EQ(std::string("a b"), PercentCodec::decode("a%20b"));
	CHECK_EQ(std::string("~"), PercentCodec::decode("%7E"));
	CHECK_EQ(std::string("\xC3\xA9"), PercentCodec::decode("%C3%A9"));
	CHECK_EQ(std::string("aB"), PercentCodec::decode("%61%42"));
}

TEST(percent, keeps_literal_characters)
{
	CHECK_EQ(std::string("plain"), PercentCodec::decode("plain"));
	CHECK_EQ(std::string("a+b"), PercentCodec::decode("a+b"));
	CHECK_EQ(std::string("a+b"), PercentCodec::decodeQueryComponent("a%2Bb"));
	CHECK_EQ(std::string(""), PercentCodec::decode(""));
}

TEST(percent, query_decoding_turns_plus_into_space)
{
	CHECK_EQ(std::string("a b"), PercentCodec::decodeQueryComponent("a+b"));
	CHECK_EQ(std::string("a b c"),
		PercentCodec::decodeQueryComponent("a+b+c"));
	CHECK_EQ(std::string(" "), PercentCodec::decodeQueryComponent("%20"));
}

TEST(percent, rejects_malformed_sequences)
{
	CHECK_THROWS(PercentCodec::decode("%"), UriError);
	CHECK_THROWS(PercentCodec::decode("%4"), UriError);
	CHECK_THROWS(PercentCodec::decode("%G1"), UriError);
	CHECK_THROWS(PercentCodec::decode("%1G"), UriError);
	CHECK_THROWS(PercentCodec::decode("a%"), UriError);
	CHECK_THROWS(PercentCodec::decode("a%4"), UriError);
	CHECK_THROWS(PercentCodec::decodeQueryComponent("%%41"), UriError);
}

TEST(percent, decodes_nul_byte)
{
	const std::string	decoded = PercentCodec::decode("%00");

	CHECK_EQ(static_cast<std::size_t>(1), decoded.size());
	CHECK_EQ(static_cast<unsigned int>(0),
		static_cast<unsigned int>(static_cast<unsigned char>(decoded[0])));
}

TEST(percent, rejects_control_characters_after_decoding)
{
	CHECK_THROWS(PercentCodec::ensureNoControlCharacters(std::string("\0", 1)),
		UriError);
	CHECK_THROWS(PercentCodec::ensureNoControlCharacters("\x1F"), UriError);
	CHECK_THROWS(PercentCodec::ensureNoControlCharacters("\x7F"), UriError);
	CHECK_THROWS(PercentCodec::ensureNoControlCharacters("\n"), UriError);
}

TEST(percent, accepts_printable_and_high_bytes)
{
	// No throw expected: a thrown UriError fails the test as an unexpected
	// exception.
	PercentCodec::ensureNoControlCharacters("printable ~");
	PercentCodec::ensureNoControlCharacters("\xC3\xA9");
	PercentCodec::ensureNoControlCharacters("");
}

TEST(percent, encodes_unsafe_bytes)
{
	CHECK_EQ(std::string("hello.txt"), PercentCodec::encode("hello.txt"));
	CHECK_EQ(std::string("b%20b.txt"), PercentCodec::encode("b b.txt"));
	CHECK_EQ(std::string("a%26b.txt"), PercentCodec::encode("a&b.txt"));
	CHECK_EQ(std::string("%3Cscript%3E"), PercentCodec::encode("<script>"));
	CHECK_EQ(std::string("caf%C3%A9"), PercentCodec::encode("caf\xc3\xa9"));
	CHECK_EQ(std::string("%00"), PercentCodec::encode(std::string("\0", 1)));
}

TEST(percent, encode_path_keeps_slashes_only)
{
	CHECK_EQ(std::string("/a%20b/c"), PercentCodec::encodePath("/a b/c"));
	CHECK_EQ(std::string("a%2Fb"), PercentCodec::encode("a/b"));
	CHECK_EQ(std::string("a%3Fb%23c"), PercentCodec::encodePath("a?b#c"));
}

TEST(percent, encode_round_trips_through_decode)
{
	CHECK_EQ(std::string("a b/c&d.txt"),
		PercentCodec::decode(PercentCodec::encode("a b/c&d.txt")));
}
