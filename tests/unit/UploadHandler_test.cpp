#include "test_framework.hpp"
#include "Config.hpp"
#include "File.hpp"
#include "HttpMethod.hpp"
#include "Location.hpp"
#include "Request.hpp"
#include "ServerConfig.hpp"
#include "UploadHandler.hpp"
#include "support/TempDir.hpp"

# include <cstddef>
# include <string>
# include <vector>

# include <unistd.h>

static void	makeLayout(const TempDir &directory)
{
	CHECK(directory.makeDirectory("www"));
	CHECK(directory.makeDirectory("store"));
}

static Config	uploadConfig(const TempDir &directory, bool withStore)
{
	std::string	text("server { listen 127.0.0.1:8080; root ");
	text += directory.child("www");
	text += "; location / { allow_methods GET HEAD POST DELETE; }";
	text += " location /upload { allow_methods GET POST DELETE;";
	if (withStore)
	{
		text += " upload_store ";
		text += directory.child("store");
		text += ";";
	}
	text += " } }";
	return (Config::loadFromString(text, "upload-test.conf"));
}

static Request	makePost(const std::string &target, const std::string &body,
	const std::string &contentType)
{
	Headers	headers;

	headers.add("Host", "test");
	if (!contentType.empty())
	{
		headers.add("Content-Type", contentType);
	}
	return (Request("POST", HttpMethod::POST, target, Uri(target), "test",
			1, 1, headers, body, false, false));
}

static Request	makeDelete(const std::string &target)
{
	Headers	headers;

	headers.add("Host", "test");
	return (Request("DELETE", HttpMethod::DELETE, target, Uri(target),
			"test", 1, 1, headers, "", false, false));
}

static std::string	readAll(const std::string &path)
{
	File	file;

	if (file.openRead(path) != File::OPENED)
	{
		return ("");
	}
	char		buffer[512];
	std::string	contents;

	for (;;)
	{
		const std::size_t	count = file.read(buffer, sizeof(buffer));

		if (count == 0)
		{
			break;
		}
		contents.append(buffer, count);
	}
	return (contents);
}

static std::string	multipartPart(const std::string &boundary,
	const std::string &filename, const std::string &data)
{
	return ("--" + boundary + "\r\n"
		"Content-Disposition: form-data; name=\"file\"; filename=\""
		+ filename + "\"\r\n"
		"Content-Type: application/octet-stream\r\n\r\n"
		+ data + "\r\n");
}

static std::string	multipartBody(const std::string &boundary,
	const std::string &filename, const std::string &data)
{
	return (multipartPart(boundary, filename, data)
		+ "--" + boundary + "--\r\n");
}

TEST(upload_handler, safe_names_strip_directories_and_refuse_unsafe_input)
{
	std::string	clean;

	CHECK(UploadHandler::safeFileName("a.txt", clean));
	CHECK_EQ(std::string("a.txt"), clean);
	CHECK(UploadHandler::safeFileName("C:\\fakepath\\b.txt", clean));
	CHECK_EQ(std::string("b.txt"), clean);
	CHECK(UploadHandler::safeFileName("../../etc/passwd", clean));
	CHECK_EQ(std::string("passwd"), clean);
	CHECK(!UploadHandler::safeFileName("..", clean));
	CHECK(!UploadHandler::safeFileName(".", clean));
	CHECK(!UploadHandler::safeFileName("", clean));
	CHECK(!UploadHandler::safeFileName("bad\nname", clean));
	CHECK(!UploadHandler::safeFileName(std::string(300, 'a'), clean));
}

TEST(upload_handler, stores_a_body_in_the_upload_store)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const ServerConfig	&server = config.serverAt(0);
	const Location	&location = server.matchLocation("/upload/hello.txt");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/hello.txt",
				"hello", "text/plain"), location, saved));
	CHECK_EQ(static_cast<std::size_t>(1), saved.size());
	CHECK_EQ(std::string("hello.txt"), saved[0]);
	CHECK_EQ(std::string("hello"), readAll(directory.child("store/hello.txt")));
}

TEST(upload_handler, a_second_upload_with_the_same_name_is_a_conflict)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/x");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/x", "one",
				"text/plain"), location, saved));
	CHECK_EQ(UploadHandler::CONFLICT, handler.store(makePost("/upload/x",
				"two", "text/plain"), location, saved));
	CHECK_EQ(std::string("one"), readAll(directory.child("store/x")));
}

TEST(upload_handler, stores_zero_byte_and_binary_bodies)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;
	const std::string	binary("a\0b\r\nc", 6);

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/empty",
				"", ""), location, saved));
	CHECK_EQ(static_cast<std::size_t>(0),
		readAll(directory.child("store/empty")).size());
	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/binary",
				binary, "application/octet-stream"), location, saved));
	CHECK_EQ(binary, readAll(directory.child("store/binary")));
}

TEST(upload_handler, stores_multipart_files)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;
	std::string	body(multipartPart("B", "one.txt", "first"));

	body += multipartPart("B", "two.txt", "second");
	body += "--B--\r\n";
	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/", body,
				"multipart/form-data; boundary=B"), location, saved));
	CHECK_EQ(static_cast<std::size_t>(2), saved.size());
	CHECK_EQ(std::string("first"), readAll(directory.child("store/one.txt")));
	CHECK_EQ(std::string("second"), readAll(directory.child("store/two.txt")));
}

TEST(upload_handler, multipart_filenames_cannot_escape_the_store)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/upload/",
				multipartBody("B", "../../escape.txt", "payload"),
				"multipart/form-data; boundary=B"), location, saved));
	CHECK_EQ(std::string("escape.txt"), saved[0]);
	CHECK_EQ(std::string("payload"),
		readAll(directory.child("store/escape.txt")));
}

TEST(upload_handler, multipart_without_a_file_part_is_rejected)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;
	const std::string	body("--B\r\nContent-Disposition: form-data; "
			"name=\"note\"\r\n\r\nignored\r\n--B--\r\n");

	CHECK_EQ(UploadHandler::BAD_REQUEST, handler.store(makePost("/upload/",
				body, "multipart/form-data; boundary=B"), location, saved));
}

TEST(upload_handler, a_body_without_a_filename_is_rejected)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::BAD_REQUEST, handler.store(makePost("/upload/",
				"payload", "text/plain"), location, saved));
}

TEST(upload_handler, a_query_filename_is_accepted)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost(
				"/upload/?filename=q.txt", "query", "text/plain"),
			location, saved));
	CHECK_EQ(std::string("q.txt"), saved[0]);
	CHECK_EQ(std::string("query"), readAll(directory.child("store/q.txt")));
}

TEST(upload_handler, stores_under_the_root_without_an_upload_store)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, false);
	const Location	&location = config.serverAt(0).matchLocation("/new.txt");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/new.txt", "body",
				"text/plain"), location, saved));
	CHECK_EQ(std::string("body"), readAll(directory.child("www/new.txt")));
}

TEST(upload_handler, a_missing_upload_store_is_forbidden)
{
	const TempDir	directory;
	CHECK(directory.makeDirectory("www"));
	const Config	config = uploadConfig(directory, true);
	const Location	&location = config.serverAt(0).matchLocation("/upload/");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::FORBIDDEN, handler.store(makePost("/upload/x",
				"body", "text/plain"), location, saved));
}

TEST(upload_handler, removes_a_regular_file)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, false);
	const Location	&location = config.serverAt(0).matchLocation("/gone.txt");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::OK, handler.store(makePost("/gone.txt", "bye",
				"text/plain"), location, saved));
	CHECK_EQ(UploadHandler::OK, handler.remove(makeDelete("/gone.txt"),
			location));
	File	probe;

	CHECK_EQ(File::MISSING, probe.openRead(directory.child("www/gone.txt")));
}

TEST(upload_handler, removing_a_missing_file_is_not_found)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, false);
	const Location	&location = config.serverAt(0).matchLocation("/nope");
	UploadHandler	handler;

	CHECK_EQ(UploadHandler::NOT_FOUND, handler.remove(makeDelete("/nope"),
			location));
}

TEST(upload_handler, removing_a_directory_is_a_conflict)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, false);
	const Location	&location = config.serverAt(0).matchLocation("/");
	UploadHandler	handler;

	CHECK_EQ(UploadHandler::CONFLICT, handler.remove(makeDelete("/"),
			location));
}

TEST(upload_handler, an_intermediate_symlink_cannot_receive_an_upload)
{
	const TempDir	directory;
	makeLayout(directory);
	CHECK(directory.makeDirectory("outside"));
	CHECK(::symlink(directory.child("outside").c_str(),
			directory.child("www/link").c_str()) == 0);
	const Config	config = uploadConfig(directory, false);
	const Location	&location = config.serverAt(0).matchLocation("/link");
	UploadHandler	handler;
	std::vector<std::string>	saved;

	CHECK_EQ(UploadHandler::FORBIDDEN, handler.store(makePost("/link/new.txt",
				"payload", "text/plain"), location, saved));
	File	probe;

	CHECK_EQ(File::MISSING,
		probe.openRead(directory.child("outside/new.txt")));
}

TEST(upload_handler, an_intermediate_symlink_cannot_be_deleted)
{
	const TempDir	directory;
	makeLayout(directory);
	CHECK(directory.makeDirectory("outside"));
	CHECK(::symlink(directory.child("outside").c_str(),
			directory.child("www/link").c_str()) == 0);
	const Config	config = uploadConfig(directory, false);
	UploadHandler	handler;
	const Location	&location = config.serverAt(0).matchLocation("/link");

	CHECK_EQ(UploadHandler::FORBIDDEN,
		handler.remove(makeDelete("/link/victim.txt"), location));
}

TEST(upload_handler, removing_a_symlink_is_forbidden)
{
	const TempDir	directory;
	makeLayout(directory);
	const Config	config = uploadConfig(directory, false);
	const std::string	link = directory.child("www/link");

	CHECK(::symlink("/etc/passwd", link.c_str()) == 0);
	UploadHandler	handler;
	const Location	&location = config.serverAt(0).matchLocation("/link");

	CHECK_EQ(UploadHandler::FORBIDDEN, handler.remove(makeDelete("/link"),
			location));
	File	probe;

	CHECK_EQ(File::DENIED, probe.openRead(link));
}
