#include "test_helpers.hpp"

#include "config/ConfigParser.hpp"
#include "http/Multipart.hpp"
#include "http/RequestHandler.hpp"
#include "utils/FileSystem.hpp"

static Response handle(
	const TempDir &directory, const Request &request, const std::string &settings)
{
	const ServerConfig server =
		ConfigParser("server { listen 80; root " + directory.path + "; " + settings + " }", "t")
			.parse()[0];

	return RequestHandler(request, server, server.findLocation(request.path)).handle();
}

static Request makeRequest(
	const std::string &method, const std::string &path, const std::string &body = "")
{
	Request request;

	request.method = method;
	request.path = path;
	request.body = body;
	return request;
}

static std::string header(const Response &response, const std::string &name)
{
	for (std::size_t i = 0; i < response.headers.size(); ++i)
		if (response.headers[i].first == name)
			return response.headers[i].second;
	return "";
}

TEST(handler, serves_a_file)
{
	TempDir directory;
	const Response response =
		(directory.addFile("a.txt", "hello"), handle(directory, makeRequest("GET", "/a.txt"), ""));

	CHECK_EQ(response.status, 200);
	CHECK_EQ(response.filePath, directory.path + "/a.txt");
	CHECK_EQ(response.fileSize, 5UL);
	CHECK_EQ(header(response, "Content-Type"), "text/plain");
}

TEST(handler, a_missing_file_is_404)
{
	TempDir directory;

	directory.addFile("a.txt", "");
	CHECK_STATUS(handle(directory, makeRequest("GET", "/b"), ""), 404);
	CHECK_STATUS(handle(directory, makeRequest("GET", "/a.txt/"), ""), 404);
}

static int conditionalStatus(const TempDir &directory, const std::string &condition)
{
	Request request = makeRequest("GET", "/a.txt");

	request.headers["if-none-match"] = condition;
	return handle(directory, request, "").status;
}

TEST(handler, a_matching_etag_is_304_without_a_file)
{
	TempDir directory;
	Request request = makeRequest("GET", "/a.txt");

	directory.addFile("a.txt", "hello");

	const std::string etag = header(handle(directory, request, ""), "ETag");

	request.headers["if-none-match"] = etag;

	const Response response = handle(directory, request, "");

	CHECK_EQ(response.status, 304);
	CHECK_EQ(response.filePath, "");
	CHECK_EQ(header(response, "ETag"), etag);
}

TEST(handler, if_none_match_is_a_list_of_complete_etags)
{
	TempDir directory;

	directory.addFile("a.txt", "hello");

	const std::string etag = header(handle(directory, makeRequest("GET", "/a.txt"), ""), "ETag");

	CHECK_EQ(conditionalStatus(directory, "\"x\" ,  " + etag + " "), 304);
	CHECK_EQ(conditionalStatus(directory, "W/" + etag), 304);
	CHECK_EQ(conditionalStatus(directory, "\"x\", \"y\""), 200);
	CHECK_EQ(conditionalStatus(directory, ""), 200);
	CHECK_EQ(conditionalStatus(directory, "\"x" + etag.substr(1)), 200);
	CHECK_EQ(conditionalStatus(directory, etag.substr(1, etag.size() - 2)), 200);
}

TEST(handler, a_star_matches_any_existing_file)
{
	TempDir directory;
	Request request = makeRequest("GET", "/missing.txt");

	directory.addFile("a.txt", "hello");
	CHECK_EQ(conditionalStatus(directory, "*"), 304);
	request.headers["if-none-match"] = "*";
	CHECK_STATUS(handle(directory, request, ""), 404);
}

TEST(handler, directories)
{
	TempDir directory;
	Request request = makeRequest("GET", "/a b");

	directory.addDirectory("a b");
	request.query = "x=1";
	CHECK_EQ(handle(directory, request, "").status, 301);
	CHECK_EQ(header(handle(directory, request, ""), "Location"), "/a%20b/?x=1");
	request.path = "/a b/";
	CHECK_STATUS(handle(directory, request, ""), 403);
	directory.addFile("a b/second.html", "");
	CHECK_EQ(handle(directory, request, "index first.html second.html;").filePath,
		directory.path + "/a b/second.html");
}

TEST(handler, a_listing_is_sorted_and_escaped)
{
	TempDir directory;

	directory.addFile("z", "");
	directory.addFile("<a&b>", "");

	const std::string page = handle(directory, makeRequest("GET", "/"), "autoindex on;").body;
	const std::size_t first = page.find("./%3Ca%26b%3E\">&lt;a&amp;b&gt;<");

	CHECK(first != std::string::npos);
	CHECK(first < page.find("./z\">z<"));
	CHECK(page.find("\"./.") == std::string::npos);
}

TEST(handler, a_redirect_wins_over_everything)
{
	TempDir directory;
	const Response response = handle(directory, makeRequest("DELETE", "/old"),
		"location /old { return 308 /new; allow_methods GET; }");

	CHECK_EQ(response.status, 308);
	CHECK_EQ(header(response, "Location"), "/new");
}

TEST(handler, a_forbidden_method_is_405_with_allow)
{
	TempDir directory;
	const Response response =
		handle(directory, makeRequest("POST", "/"), "allow_methods HEAD GET;");

	CHECK_EQ(response.status, 405);
	CHECK_EQ(header(response, "Allow"), "GET, HEAD");
}

TEST(handler, a_configured_error_page_is_used)
{
	TempDir directory;

	directory.addFile("405.html", "custom");
	CHECK_EQ(
		handle(directory, makeRequest("POST", "/"), "allow_methods GET; error_page 405 /405.html;")
			.filePath,
		directory.path + "/405.html");
	CHECK_EQ(
		handle(directory, makeRequest("POST", "/"), "allow_methods GET; error_page 405 /gone.html;")
			.filePath,
		"");
}

TEST(handler, stores_a_plain_body)
{
	TempDir directory;
	const std::string settings =
		"location /up { upload_store " + directory.addDirectory("store") + "; }";
	const std::string binary("a\0\r\n\xff", 5);

	CHECK_EQ(handle(directory, makeRequest("POST", "/up/a.bin", binary), settings).status, 201);
	CHECK_EQ(directory.read("store/a.bin"), binary);
	CHECK_STATUS(handle(directory, makeRequest("POST", "/up/a.bin", "other"), settings), 409);
	CHECK_EQ(directory.read("store/a.bin"), binary);
}

TEST(handler, an_upload_never_writes_through_a_link)
{
	TempDir directory;
	const std::string settings =
		"location /up { upload_store " + directory.addDirectory("store") + "; }";
	const std::string outside = directory.path + "/outside.txt";

	directory.addLink("store/link", outside);
	CHECK_STATUS(handle(directory, makeRequest("POST", "/up/link", "x"), settings), 500);
	CHECK(!fileExists(outside));
}

TEST(handler, a_link_is_served_and_deleted_as_a_file)
{
	TempDir directory;

	directory.addFile("real.txt", "hello");
	directory.addLink("link.txt", directory.path + "/real.txt");
	CHECK_EQ(handle(directory, makeRequest("GET", "/link.txt"), "").fileSize, 5UL);
	CHECK_EQ(handle(directory, makeRequest("DELETE", "/link.txt"), "").status, 204);
	CHECK(fileExists(directory.path + "/real.txt"));
}

TEST(handler, invents_a_name_when_the_url_has_none)
{
	TempDir directory;
	const std::string settings =
		"location /up { upload_store " + directory.addDirectory("store") + "; }";

	handle(directory, makeRequest("POST", "/up", "1"), settings);
	handle(directory, makeRequest("POST", "/up/", "2"), settings);
	CHECK_EQ(directory.read("store/upload_1"), "1");
	CHECK_EQ(directory.read("store/upload_2"), "2");
}

TEST(handler, a_name_has_a_maximum_length)
{
	TempDir directory;
	const std::string settings = "upload_store " + directory.path + ";";
	const std::string longest(255, 'a');

	CHECK_EQ(handle(directory, makeRequest("POST", "/" + longest), settings).status, 201);
	CHECK_STATUS(handle(directory, makeRequest("POST", "/" + longest + "a"), settings), 400);
}

TEST(handler, uploads_need_a_usable_store)
{
	TempDir directory;

	CHECK_STATUS(handle(directory, makeRequest("POST", "/a", "x"), ""), 403);
	CHECK_STATUS(
		handle(directory, makeRequest("POST", "/a", "x"), "upload_store /nonexistent;"), 403);
}

TEST(handler, an_uploaded_name_cannot_leave_the_store)
{
	TempDir directory;
	const std::string settings = "upload_store " + directory.addDirectory("store") + ";";
	Request request = makeRequest("POST", "/",
		"--B\r\nContent-Disposition: form-data; name=\"f\"; "
		"filename=\"C:\\x/../../evil.txt\"\r\n\r\ndata\r\n--B--\r\n");

	request.headers["content-type"] = "multipart/form-data; boundary=B";
	CHECK_EQ(handle(directory, request, settings).status, 201);
	CHECK_EQ(directory.read("store/evil.txt"), "data");
	request.body = "--B\r\nContent-Disposition: form-data; "
				   "filename=\"..\"\r\n\r\ndata\r\n--B--\r\n";
	CHECK_STATUS(handle(directory, request, settings), 400);
	request.body = "--B\r\nContent-Disposition: form-data; name=\"text\"\r\n"
				   "\r\nno file\r\n--B--\r\n";
	CHECK_STATUS(handle(directory, request, settings), 400);
}

TEST(handler, deletes_files_only)
{
	TempDir directory;

	directory.addFile("a.txt", "");
	directory.addDirectory("d");
	CHECK_EQ(handle(directory, makeRequest("DELETE", "/a.txt"), "").status, 204);
	CHECK(!fileExists(directory.path + "/a.txt"));
	CHECK_STATUS(handle(directory, makeRequest("DELETE", "/a.txt"), ""), 404);
	CHECK_STATUS(handle(directory, makeRequest("DELETE", "/d"), ""), 409);
}

TEST(handler, deleting_a_directory_keeps_its_index)
{
	TempDir directory;

	directory.addFile("index.html", "precious");
	CHECK_STATUS(handle(directory, makeRequest("DELETE", "/"), ""), 409);
	CHECK_EQ(directory.read("index.html"), "precious");
}

TEST(handler, recognises_scripts)
{
	TempDir directory;
	const std::string text = "server { listen 80; root " + directory.path +
		"; index i.py; cgi_path .py /bin/sh; allow_methods GET DELETE; }";
	const ServerConfig server = ConfigParser(text, "t").parse()[0];
	const Location &location = server.defaults;

	directory.addFile("i.py", "");
	CHECK(RequestHandler(makeRequest("GET", "/x.py"), server, location).isCgi());
	CHECK(RequestHandler(makeRequest("GET", "/"), server, location).isCgi());
	CHECK(!RequestHandler(makeRequest("GET", "/x.txt"), server, location).isCgi());
	CHECK(!RequestHandler(makeRequest("POST", "/x.py"), server, location).isCgi());
	CHECK(!RequestHandler(makeRequest("DELETE", "/x.py"), server, location).isCgi());
}

TEST(multipart, reads_files_and_skips_fields)
{
	const std::string content("x\r\n--Bo\0y", 9);
	const std::vector<UploadedFile> files = parseMultipart("Multipart/Form-Data; Boundary=\"Bnd\"",
		"--Bnd\r\nContent-Disposition: form-data; name=\"t\"\r\n\r\ntext"
		"\r\n--Bnd\r\ncontent-disposition: form-data; Filename=\"a b\""
		"\r\n\r\n" +
			content +
			"\r\n--Bnd\r\n"
			"Content-Disposition: form-data; filename=\"empty\"\r\n\r\n"
			"\r\n--Bnd--");

	CHECK_EQ(files.size(), 2UL);
	CHECK_EQ(files[0].name, "a b");
	CHECK_EQ(files[0].content, content);
	CHECK_EQ(files[1].content, "");
}

TEST(multipart, rejects_malformed_bodies)
{
	const std::string type = "multipart/form-data; boundary=B";

	CHECK_STATUS(parseMultipart("multipart/form-data", "--B--"), 400);
	CHECK_STATUS(parseMultipart(type, ""), 400);
	CHECK_STATUS(parseMultipart(type, "hello"), 400);
	CHECK_STATUS(parseMultipart(type, "--B"), 400);
	CHECK_STATUS(parseMultipart(type, "--B\r\nA: b\r\n\r\nno end"), 400);
	CHECK_STATUS(parseMultipart(type, "--B\r\nno empty line\r\n--B--"), 400);
}
