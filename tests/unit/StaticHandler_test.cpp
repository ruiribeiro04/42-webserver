#include "test_framework.hpp"
#include "Config.hpp"
#include "File.hpp"
#include "HttpMethod.hpp"
#include "HttpStatus.hpp"
#include "Request.hpp"
#include "Response.hpp"
#include "StaticHandler.hpp"
#include "support/TempDir.hpp"

# include <cstddef>
# include <string>

# include <unistd.h>

static Config	handlerConfig(void)
{
	return (Config::loadFromString(
		"server {"
		" listen 127.0.0.1:8080;"
		" root tests/fixtures/static;"
		" index index.html;"
		" error_page 404 /errors/404.html;"
		" location / { allow_methods GET HEAD; }"
		" location /listing { autoindex on; allow_methods GET HEAD; }"
		" location /old { return 301 /new; }"
		" location /post { allow_methods GET POST; }"
		" location /put { allow_methods PUT; }"
		"}", "static-test.conf"));
}

static Request	makeRequest(const std::string &method,
	const std::string &target)
{
	Headers	headers;

	headers.add("Host", "test");
	return (Request(method, HttpMethod::fromName(method), target,
			Uri(target), "test", 1, 1, headers, "", true, false));
}

static Request	makeConditionalRequest(const std::string &target,
	const std::string &etag)
{
	Headers	headers;

	headers.add("Host", "test");
	headers.add("If-None-Match", etag);
	return (Request("GET", HttpMethod::GET, target, Uri(target), "test",
			1, 1, headers, "", true, false));
}

static StaticHandler::Outcome	run(const Config &config,
	const Request &request, Response &response, File &file)
{
	StaticHandler		handler;
	const ServerConfig	&server = config.serverAt(0);

	return (handler.handle(request, server,
			server.matchLocation(request.uri().path()), response, file));
}

TEST(static_handler, serves_the_index_with_a_streamed_file)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/"), response, file);
	std::string		contentType;
	std::string		length;

	CHECK_EQ(StaticHandler::STREAM, outcome);
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK(file.isOpen());
	CHECK_EQ(static_cast<std::size_t>(149), file.size());
	CHECK(response.getHeader("Content-Type", contentType));
	CHECK_EQ(std::string("text/html"), contentType);
	CHECK(response.getHeader("Content-Length", length));
	CHECK_EQ(std::string("149"), length);
}

TEST(static_handler, serves_a_plain_file_with_its_media_type)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/hello.txt"), response, file);
	std::string		contentType;

	CHECK_EQ(StaticHandler::STREAM, outcome);
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK_EQ(static_cast<std::size_t>(14), file.size());
	CHECK(response.getHeader("Content-Type", contentType));
	CHECK_EQ(std::string("text/plain"), contentType);
}

TEST(static_handler, a_missing_path_uses_the_configured_error_page)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/nowhere"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_NOT_FOUND, response.status());
	CHECK(!file.isOpen());
	CHECK(response.body().find("custom 404") != std::string::npos);
}

TEST(static_handler, a_directory_without_a_slash_redirects)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/sub?page=2"), response, file);
	std::string		location;

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_MOVED_PERMANENTLY, response.status());
	CHECK(!file.isOpen());
	CHECK(response.getHeader("Location", location));
	CHECK_EQ(std::string("/sub/?page=2"), location);
}

TEST(static_handler, a_directory_slash_serves_its_index)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/sub/"), response, file);

	CHECK_EQ(StaticHandler::STREAM, outcome);
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK(file.isOpen());
	CHECK_EQ(static_cast<std::size_t>(141), file.size());
}

TEST(static_handler, a_directory_without_an_index_is_forbidden)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/noindex/"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_FORBIDDEN, response.status());
	CHECK(!file.isOpen());
}

TEST(static_handler, autoindex_lists_and_escapes_names)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/listing/"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK(!file.isOpen());
	CHECK(response.body().find("Index of /listing/") != std::string::npos);
	CHECK(response.body().find("href=\"a.txt\"") != std::string::npos);
	CHECK(response.body().find("href=\"b%20b.txt\"") != std::string::npos);
	CHECK(response.body().find("a&amp;b.txt") != std::string::npos);
	CHECK(response.body().find("a&b.txt") == std::string::npos);
}

TEST(static_handler, a_redirect_location_wins)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/old"), response, file);
	std::string		location;

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_MOVED_PERMANENTLY, response.status());
	CHECK(response.getHeader("Location", location));
	CHECK_EQ(std::string("/new"), location);
}

TEST(static_handler, a_disallowed_method_is_405_with_allow)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("POST", "/"), response, file);
	std::string		allow;

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_METHOD_NOT_ALLOWED, response.status());
	CHECK(response.getHeader("Allow", allow));
	CHECK_EQ(std::string("GET, HEAD"), allow);
}

TEST(static_handler, an_allowed_but_unimplemented_method_is_501)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("PUT", "/put"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_NOT_IMPLEMENTED, response.status());
}

TEST(static_handler, symlinks_are_forbidden)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/link-out"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_FORBIDDEN, response.status());
	CHECK(!file.isOpen());
}

TEST(static_handler, an_intermediate_symlink_is_forbidden)
{
	TempDir		directory;
	CHECK(directory.makeDirectory("www"));
	CHECK(directory.makeDirectory("outside"));
	CHECK(::symlink(directory.child("outside").c_str(),
			directory.child("www/link").c_str()) == 0);
	const Config	config = Config::loadFromString("server {"
			" listen 127.0.0.1:8080; root " + directory.child("www")
			+ "; location / { allow_methods GET HEAD; } }",
			"static-test.conf");
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("GET", "/link/secret.txt"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_FORBIDDEN, response.status());
	CHECK(!file.isOpen());
}

TEST(static_handler, head_requests_are_handled_like_get)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeRequest("HEAD", "/hello.txt"), response, file);

	CHECK_EQ(StaticHandler::STREAM, outcome);
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());
	CHECK(file.isOpen());
}

static Request	makeUploadRequest(const std::string &method,
	const std::string &target, const std::string &body,
	const std::string &contentType)
{
	Headers	headers;

	headers.add("Host", "test");
	if (!contentType.empty())
	{
		headers.add("Content-Type", contentType);
	}
	return (Request(method, HttpMethod::fromName(method), target, Uri(target),
			"test", 1, 1, headers, body, false, false));
}

static Config	uploadConfig(const TempDir &directory)
{
	const std::string	text("server { listen 127.0.0.1:8080; root "
			+ directory.child("www")
			+ "; location / { allow_methods GET HEAD POST; }"
			" location /upload { allow_methods GET POST DELETE;"
			" upload_store " + directory.child("store") + "; } }");

	return (Config::loadFromString(text, "upload-test.conf"));
}

TEST(static_handler, post_creates_a_file_and_returns_201)
{
	const TempDir	directory;

	CHECK(directory.makeDirectory("www"));
	CHECK(directory.makeDirectory("store"));
	const Config	config = uploadConfig(directory);
	Response		response;
	File			file;
	const StaticHandler::Outcome	outcome = run(config,
			makeUploadRequest("POST", "/upload/hello.txt", "hi",
				"text/plain"), response, file);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_CREATED, response.status());
	CHECK(response.body().find("hello.txt") != std::string::npos);
	File	stored;

	CHECK_EQ(File::OPENED, stored.openRead(directory.child("store/hello.txt")));
}

TEST(static_handler, post_to_an_existing_name_is_409)
{
	const TempDir	directory;

	CHECK(directory.makeDirectory("www"));
	CHECK(directory.makeDirectory("store"));
	const Config	config = uploadConfig(directory);
	Response		response;
	File			file;

	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeUploadRequest("POST", "/upload/x", "one", "text/plain"),
			response, file));
	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeUploadRequest("POST", "/upload/x", "two", "text/plain"),
			response, file));
	CHECK_EQ(HttpStatus::HTTP_CONFLICT, response.status());
}

TEST(static_handler, delete_removes_a_file_and_returns_204)
{
	const TempDir	directory;

	CHECK(directory.makeDirectory("www"));
	const Config	config = Config::loadFromString(
			"server { listen 127.0.0.1:8080; root "
			+ directory.child("www")
			+ "; location / { allow_methods GET HEAD POST DELETE; } }",
			"delete-test.conf");
	Response		response;
	File			file;

	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeUploadRequest("POST", "/gone.txt", "bye", "text/plain"),
			response, file));
	CHECK_EQ(HttpStatus::HTTP_CREATED, response.status());
	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeUploadRequest("DELETE", "/gone.txt", "", ""),
			response, file));
	CHECK_EQ(HttpStatus::HTTP_NO_CONTENT, response.status());
	File	probe;

	CHECK_EQ(File::MISSING, probe.openRead(directory.child("www/gone.txt")));
}

TEST(static_handler, delete_of_a_missing_path_is_404)
{
	const TempDir	directory;

	CHECK(directory.makeDirectory("www"));
	const Config	config = Config::loadFromString(
			"server { listen 127.0.0.1:8080; root "
			+ directory.child("www")
			+ "; location / { allow_methods GET HEAD DELETE; } }",
			"delete-test.conf");
	Response		response;
	File			file;

	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeUploadRequest("DELETE", "/nope", "", ""), response, file));
	CHECK_EQ(HttpStatus::HTTP_NOT_FOUND, response.status());
}

TEST(static_handler, static_files_carry_validators)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;

	CHECK_EQ(StaticHandler::STREAM, run(config,
			makeRequest("GET", "/hello.txt"), response, file));
	std::string	etag;
	std::string	lastModified;

	CHECK(response.getHeader("ETag", etag));
	CHECK(etag.size() > 2 && etag[0] == '"');
	CHECK(response.getHeader("Last-Modified", lastModified));
	CHECK(lastModified.find("GMT") != std::string::npos);
}

TEST(static_handler, matching_etag_returns_304)
{
	const Config	config = handlerConfig();
	Response		first;
	File			file;

	CHECK_EQ(StaticHandler::STREAM, run(config,
			makeRequest("GET", "/hello.txt"), first, file));
	std::string	etag;

	CHECK(first.getHeader("ETag", etag));
	Response	response;
	File		unused;
	const StaticHandler::Outcome	outcome = run(config,
			makeConditionalRequest("/hello.txt", etag), response, unused);

	CHECK_EQ(StaticHandler::COMPLETE, outcome);
	CHECK_EQ(HttpStatus::HTTP_NOT_MODIFIED, response.status());
	CHECK(!unused.isOpen());
	CHECK(response.body().empty());
}

TEST(static_handler, a_stale_or_absent_etag_streams_the_file)
{
	const Config	config = handlerConfig();
	Response		response;
	File			file;

	CHECK_EQ(StaticHandler::STREAM, run(config,
			makeConditionalRequest("/hello.txt", "\"nope\""), response,
			file));
	CHECK_EQ(HttpStatus::HTTP_OK, response.status());

	Response	star;
	File		unused;

	CHECK_EQ(StaticHandler::COMPLETE, run(config,
			makeConditionalRequest("/hello.txt", "*"), star, unused));
	CHECK_EQ(HttpStatus::HTTP_NOT_MODIFIED, star.status());
}
