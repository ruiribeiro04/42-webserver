#include "test_framework.hpp"
#include "http/Mime.hpp"

#include <string>

namespace http = webserv::http;

TEST(mime, common_types)
{
	CHECK_EQ(std::string("text/html"), http::Mime::forPath("index.html"));
	CHECK_EQ(std::string("text/css"), http::Mime::forPath("style.css"));
	CHECK_EQ(std::string("text/javascript"), http::Mime::forPath("app.js"));
	CHECK_EQ(std::string("application/json"), http::Mime::forPath("data.json"));
	CHECK_EQ(std::string("text/plain"), http::Mime::forPath("notes.txt"));
	CHECK_EQ(std::string("image/png"), http::Mime::forPath("logo.png"));
	CHECK_EQ(std::string("image/jpeg"), http::Mime::forPath("photo.JPEG"));
	CHECK_EQ(std::string("application/pdf"), http::Mime::forPath("doc.pdf"));
}

TEST(mime, extension_is_case_insensitive)
{
	CHECK_EQ(std::string("text/html"), http::Mime::forPath("INDEX.HTML"));
	CHECK_EQ(std::string("image/jpeg"), http::Mime::forPath("A.JpG"));
}

TEST(mime, uses_the_last_extension)
{
	CHECK_EQ(std::string("application/gzip"), http::Mime::forPath("archive.tar.gz"));
	CHECK_EQ(std::string("text/html"), http::Mime::forPath("dir.v2/page.html"));
}

TEST(mime, unknown_or_missing_extension_falls_back)
{
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath("binary"));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath("file.unknownext"));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath("file."));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath(".hidden"));
	CHECK_EQ(std::string("application/json"), http::Mime::forPath(".config.json"));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath("dir/.hidden"));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath("dir.d/file"));
	CHECK_EQ(std::string("application/octet-stream"), http::Mime::forPath(""));
}

TEST(mime, returned_reference_survives_later_calls)
{
	const std::string	*kept = &http::Mime::forPath("logo.png");

	CHECK_EQ(std::string("image/png"), *kept);
	http::Mime::forPath("style.css");
	http::Mime::forPath("another.unknown");
	CHECK_EQ(std::string("image/png"), *kept);
}
