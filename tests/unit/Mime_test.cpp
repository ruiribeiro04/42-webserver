#include "test_framework.hpp"
#include "Mime.hpp"

#include <string>

TEST(mime, common_types)
{
	CHECK_EQ(std::string("text/html"), Mime::forPath("index.html"));
	CHECK_EQ(std::string("text/css"), Mime::forPath("style.css"));
	CHECK_EQ(std::string("text/javascript"), Mime::forPath("app.js"));
	CHECK_EQ(std::string("application/json"), Mime::forPath("data.json"));
	CHECK_EQ(std::string("text/plain"), Mime::forPath("notes.txt"));
	CHECK_EQ(std::string("image/png"), Mime::forPath("logo.png"));
	CHECK_EQ(std::string("image/jpeg"), Mime::forPath("photo.JPEG"));
	CHECK_EQ(std::string("application/pdf"), Mime::forPath("doc.pdf"));
}

TEST(mime, extension_is_case_insensitive)
{
	CHECK_EQ(std::string("text/html"), Mime::forPath("INDEX.HTML"));
	CHECK_EQ(std::string("image/jpeg"), Mime::forPath("A.JpG"));
}

TEST(mime, uses_the_last_extension)
{
	CHECK_EQ(std::string("application/gzip"), Mime::forPath("archive.tar.gz"));
	CHECK_EQ(std::string("text/html"), Mime::forPath("dir.v2/page.html"));
}

TEST(mime, unknown_or_missing_extension_falls_back)
{
	CHECK_EQ(std::string("application/octet-stream"),
		Mime::forPath("binary"));
	CHECK_EQ(std::string("application/octet-stream"),
		Mime::forPath("file.unknownext"));
	CHECK_EQ(std::string("application/octet-stream"), Mime::forPath("file."));
	CHECK_EQ(std::string("application/octet-stream"), Mime::forPath(".hidden"));
	CHECK_EQ(std::string("application/json"), Mime::forPath(".config.json"));
	CHECK_EQ(std::string("application/octet-stream"),
		Mime::forPath("dir/.hidden"));
	CHECK_EQ(std::string("application/octet-stream"),
		Mime::forPath("dir.d/file"));
	CHECK_EQ(std::string("application/octet-stream"), Mime::forPath(""));
}

TEST(mime, returned_reference_survives_later_calls)
{
	const std::string	*kept = &Mime::forPath("logo.png");

	CHECK_EQ(std::string("image/png"), *kept);
	Mime::forPath("style.css");
	Mime::forPath("another.unknown");
	CHECK_EQ(std::string("image/png"), *kept);
}
