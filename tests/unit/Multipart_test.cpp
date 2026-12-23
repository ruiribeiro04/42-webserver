#include "test_framework.hpp"
#include "HttpError.hpp"
#include "HttpStatus.hpp"
#include "Multipart.hpp"

# include <cstddef>
# include <string>

TEST(multipart, detects_the_media_type)
{
	CHECK(Multipart::isMultipart("multipart/form-data; boundary=x"));
	CHECK(Multipart::isMultipart("Multipart/Form-Data"));
	CHECK(!Multipart::isMultipart("application/x-www-form-urlencoded"));
	CHECK(!Multipart::isMultipart(""));
	CHECK(!Multipart::isMultipart("text/plain; note=multipart/form-data"));
}

TEST(multipart, extracts_plain_and_quoted_boundaries)
{
	CHECK_EQ(std::string("abc123"),
		Multipart::boundary("multipart/form-data; boundary=abc123"));
	CHECK_EQ(std::string("a b"),
		Multipart::boundary("multipart/form-data; boundary=\"a b\""));
	CHECK_EQ(std::string("xyz"),
		Multipart::boundary("MULTIPART/FORM-DATA; Boundary=xyz; charset=utf-8"));
	CHECK_THROWS(Multipart::boundary("multipart/form-data"),
		HttpError);
	CHECK_THROWS(Multipart::boundary("multipart/form-data; boundary="),
		HttpError);
	CHECK_THROWS(Multipart::boundary("multipart/form-data; boundary=\"\""),
		HttpError);
}

TEST(multipart, finds_the_filename_parameter)
{
	std::string	name;

	CHECK(Multipart::filenameOf(
			"form-data; name=\"file\"; filename=\"a.txt\"", name));
	CHECK_EQ(std::string("a.txt"), name);
	CHECK(Multipart::filenameOf("form-data; filename=plain.txt", name));
	CHECK_EQ(std::string("plain.txt"), name);
	CHECK(!Multipart::filenameOf("form-data; name=\"file\"", name));
	CHECK(!Multipart::filenameOf("form-data; filename=\"\"", name));
}

TEST(multipart, parses_one_file_and_skips_text_fields)
{
	const std::string	body("--XyZ\r\n"
		"Content-Disposition: form-data; name=\"file\"; "
		"filename=\"a.txt\"\r\n"
		"Content-Type: text/plain\r\n"
		"\r\n"
		"alpha\r\n"
		"--XyZ\r\n"
		"Content-Disposition: form-data; name=\"note\"\r\n"
		"\r\n"
		"ignored\r\n"
		"--XyZ--\r\n");
	Multipart::Parts	parts;

	Multipart::parse(body, "XyZ", parts);
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(std::string("a.txt"), parts[0].filename);
	CHECK_EQ(std::string("alpha"), parts[0].data);
	CHECK_EQ(std::string("text/plain"), parts[0].contentType);
}

TEST(multipart, parses_several_files)
{
	const std::string	body("--B\r\n"
		"Content-Disposition: form-data; name=\"f\"; filename=\"one\"\r\n"
		"\r\n"
		"1\r\n"
		"--B\r\n"
		"Content-Disposition: form-data; name=\"f\"; filename=\"two\"\r\n"
		"\r\n"
		"22\r\n"
		"--B--\r\n");
	Multipart::Parts	parts;

	Multipart::parse(body, "B", parts);
	CHECK_EQ(static_cast<std::size_t>(2), parts.size());
	CHECK_EQ(std::string("one"), parts[0].filename);
	CHECK_EQ(std::string("22"), parts[1].data);
}

TEST(multipart, keeps_binary_data_and_embedded_crlf)
{
	const std::string	payload("a\r\nb\0c", 6);
	std::string			body("--B\r\nContent-Disposition: form-data; "
			"name=\"f\"; filename=\"bin\"\r\n\r\n");

	body += payload;
	body += "\r\n--B--\r\n";
	Multipart::Parts	parts;

	Multipart::parse(body, "B", parts);
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK_EQ(payload, parts[0].data);
}

TEST(multipart, accepts_an_empty_file)
{
	const std::string	body("--B\r\n"
		"Content-Disposition: form-data; name=\"f\"; filename=\"empty\"\r\n"
		"\r\n"
		"\r\n--B--\r\n");
	Multipart::Parts	parts;

	Multipart::parse(body, "B", parts);
	CHECK_EQ(static_cast<std::size_t>(1), parts.size());
	CHECK(parts[0].data.empty());
}

TEST(multipart, rejects_malformed_framing)
{
	Multipart::Parts	parts;

	CHECK_THROWS(Multipart::parse("no boundary here", "B", parts),
		HttpError);
	CHECK_THROWS(Multipart::parse("--Bxx", "B", parts), HttpError);
	CHECK_THROWS(Multipart::parse("--B\r\n"
			"Content-Disposition: form-data; filename=\"a\"\r\n"
			"\r\n"
			"unterminated", "B", parts), HttpError);
	CHECK_THROWS(Multipart::parse("--B\r\n\r\nx\r\n--B--\r\n", "B", parts),
		HttpError);
	CHECK_THROWS(Multipart::parse("--B--\r\ntrailing", "B", parts),
		HttpError);
	CHECK_THROWS(Multipart::parse("--B\r\n"
			"Content-Disposition: form-data; filename=\"a\"\r\n\r\n"
			"x\r\n--B--\r\nextra", "B", parts), HttpError);
}

TEST(multipart, caps_the_number_of_parts)
{
	std::string	body;

	for (std::size_t index = 0; index <= Multipart::MAX_PARTS; ++index)
	{
		body += "--B\r\nContent-Disposition: form-data; name=\"f\"; "
			"filename=\"x\"\r\n\r\n""1\r\n";
	}
	body += "--B--\r\n";

	Multipart::Parts	parts;

	CHECK_THROWS(Multipart::parse(body, "B", parts), HttpError);
	try
	{
		Multipart::parse(body, "B", parts);
	}
	catch (const HttpError &error)
	{
		CHECK_EQ(static_cast<unsigned>(
				HttpStatus::HTTP_CONTENT_TOO_LARGE), error.status());
	}
}

TEST(multipart, caps_a_part_header_block)
{
	std::string	body("--B\r\nContent-Disposition: form-data; ");

	body += std::string(Multipart::MAX_PART_HEADER + 10, 'x');
	body += "\r\n\r\n" "data\r\n--B--\r\n";
	Multipart::Parts	parts;

	CHECK_THROWS(Multipart::parse(body, "B", parts), HttpError);
}
