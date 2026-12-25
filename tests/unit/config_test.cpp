#include "test_helpers.hpp"

#include "config/ConfigParser.hpp"

#include <stdexcept>

static std::vector<ServerConfig> parse(const std::string &text)
{
	return ConfigParser(text, "test.conf").parse();
}

static ServerConfig parseServer(const std::string &settings)
{
	return parse("server { listen 80; " + settings + " }")[0];
}

static std::string errorOf(const std::string &text)
{
	try
	{
		parse(text);
	}
	catch (const std::runtime_error &error)
	{
		return error.what();
	}
	return "";
}

static bool rejected(const std::string &settings)
{
	return !errorOf("server { listen 80; " + settings + " }").empty();
}

TEST(config, has_defaults)
{
	const ServerConfig server = parse("server { listen 8080; }")[0];

	CHECK_EQ(server.listenAddresses.size(), 1UL);
	CHECK_EQ(server.listenAddresses[0].host, "0.0.0.0");
	CHECK_EQ(server.listenAddresses[0].port, 8080);
	CHECK_EQ(server.defaults.root, "www");
	CHECK_EQ(server.defaults.indexFiles[0], "index.html");
	CHECK_EQ(server.defaults.maxBodySize, 1024UL * 1024UL);
	CHECK(!server.defaults.autoindex);
	CHECK(server.defaults.allowsMethod("DELETE"));
	CHECK_EQ(server.defaults.uploadStore, "");
}

TEST(config, reads_every_setting)
{
	const Location location =
		parseServer("location /a { root /srv;"
					" index a.html b.html; autoindex on; allow_methods GET POST;"
					" client_max_body_size 2k; upload_store up; error_page 404 /4.html;"
					" cgi_path .PY /usr/bin/python3; return 302 /b; }")
			.locations[0];

	CHECK_EQ(location.path, "/a");
	CHECK_EQ(location.root, "/srv");
	CHECK_EQ(location.indexFiles.size(), 2UL);
	CHECK(location.autoindex);
	CHECK(location.allowsMethod("POST"));
	CHECK(!location.allowsMethod("DELETE"));
	CHECK_EQ(location.maxBodySize, 2048UL);
	CHECK_EQ(location.uploadStore, "up");
	CHECK_EQ(location.errorPages.find(404)->second, "/4.html");
	CHECK_EQ(location.cgiInterpreters.find(".py")->second, "/usr/bin/python3");
	CHECK_EQ(location.redirectStatus, 302);
	CHECK_EQ(location.redirectTarget, "/b");
}

TEST(config, a_location_inherits_what_is_written_after_it)
{
	const ServerConfig server =
		parseServer("location /a { autoindex on; }"
					" root /srv; client_max_body_size 5; error_page 404 /4.html;");

	CHECK_EQ(server.locations[0].root, "/srv/a");
	CHECK_EQ(server.locations[0].maxBodySize, 5UL);
	CHECK_EQ(server.locations[0].errorPages.size(), 1UL);
	CHECK(server.locations[0].autoindex);
	CHECK(!server.defaults.autoindex);
}

TEST(config, a_location_adds_to_the_inherited_error_pages)
{
	const Location location = parseServer("error_page 404 /a; error_page 500 /b;"
										  "location /x { error_page 404 /c; }")
								  .locations[0];

	CHECK_EQ(location.errorPages.find(404)->second, "/c");
	CHECK_EQ(location.errorPages.find(500)->second, "/b");
}

TEST(config, sizes_have_units)
{
	CHECK_EQ(parseServer("client_max_body_size 7;").defaults.maxBodySize, 7UL);
	CHECK_EQ(parseServer("client_max_body_size 2K;").defaults.maxBodySize, 2048UL);
	CHECK_EQ(parseServer("client_max_body_size 1g;").defaults.maxBodySize, 1UL << 30);
}

TEST(config, comments_and_spacing_do_not_matter)
{
	const ServerConfig server = parse("# {\r\nserver{listen 80;#x\n"
									  "root /a;index i.html;}")[0];

	CHECK_EQ(server.defaults.root, "/a");
}

TEST(config, finds_the_longest_location)
{
	const ServerConfig server = parseServer("location / {} "
											"location /files/ {} location /files/big {}");

	CHECK_EQ(server.findLocation("/").path, "/");
	CHECK_EQ(server.findLocation("/files").path, "/files");
	CHECK_EQ(server.findLocation("/files/a").path, "/files");
	CHECK_EQ(server.findLocation("/files/big/a").path, "/files/big");
	CHECK_EQ(server.findLocation("/files/bigger").path, "/files");
	CHECK_EQ(server.findLocation("/files2").path, "/");
}

TEST(config, uses_the_server_settings_when_no_location_matches)
{
	const ServerConfig server = parseServer("root /srv; location /a {}");

	CHECK_EQ(server.findLocation("/b").root, "/srv");
	CHECK_EQ(server.findLocation("/b/c").filePathFor("/b/c"), "/srv/b/c");
}

TEST(config, a_location_root_replaces_the_location_path)
{
	const ServerConfig server =
		parseServer("root /srv;"
					"location /kapouet { root /tmp/www; } location /files {}");

	CHECK_EQ(
		server.locations[0].filePathFor("/kapouet/pouic/toto/pouet"), "/tmp/www/pouic/toto/pouet");
	CHECK_EQ(server.locations[0].filePathFor("/kapouet"), "/tmp/www");
	CHECK_EQ(server.locations[1].filePathFor("/files/a"), "/srv/files/a");
}

TEST(config, rejects_bad_structure)
{
	CHECK(!errorOf("").empty());
	CHECK(!errorOf("server").empty());
	CHECK(!errorOf("server {").empty());
	CHECK(!errorOf("listen 80;").empty());
	CHECK(!errorOf("server { root a; }").empty());
	CHECK(!errorOf("server { listen 80 }").empty());
	CHECK(!errorOf("server { listen 80; } }").empty());
	CHECK(rejected("location"));
	CHECK(rejected("location a {}"));
	CHECK(rejected("location /a { location /b {} }"));
	CHECK(rejected("location /a {} location /a {}"));
	CHECK(rejected(";"));
}

TEST(config, rejects_bad_listen_values)
{
	CHECK(!errorOf("server { listen 0; }").empty());
	CHECK(!errorOf("server { listen 65536; }").empty());
	CHECK(!errorOf("server { listen a:b; }").empty());
	CHECK(!errorOf("server { listen :80; }").empty());
	CHECK(!errorOf("server { listen 80 81; }").empty());
	CHECK(!errorOf("server { listen 80; } server { listen 80; }").empty());
	CHECK(!errorOf("server { listen 80; listen 80; }").empty());
	CHECK(errorOf("server { listen 80; } server { listen 81; }").empty());
}

TEST(config, rejects_bad_values)
{
	CHECK(rejected("root;"));
	CHECK(rejected("root \"www\";"));
	CHECK(rejected("root a b;"));
	CHECK(rejected("root a; root b;"));
	CHECK(rejected("index;"));
	CHECK(rejected("autoindex yes;"));
	CHECK(rejected("allow_methods;"));
	CHECK(rejected("allow_methods BREW;"));
	CHECK(rejected("client_max_body_size m;"));
	CHECK(rejected("client_max_body_size 1x;"));
	CHECK(rejected("client_max_body_size 99999999999999999g;"));
	CHECK(rejected("error_page 200 /a;"));
	CHECK(rejected("error_page 404;"));
	CHECK(rejected("cgi_path py /usr/bin/python3;"));
	CHECK(rejected("cgi_path .py python3;"));
	CHECK(rejected("return 301 /a;"));
	CHECK(rejected("location /a { return 200 /a; }"));
	CHECK(rejected("location /a { listen 81; }"));
}

TEST(config, errors_say_where)
{
	CHECK_EQ(errorOf("server {\n\tlisten 80;\n\tcolour blue;\n}\n"),
		"test.conf:3: unknown or misplaced directive 'colour'");
}

TEST(config, the_example_files_load)
{
	CHECK_EQ(loadConfigFile("configs/default.conf").size(), 1UL);
	CHECK_EQ(loadConfigFile("configs/two-sites.conf").size(), 2UL);
}

TEST(config, a_missing_file_or_a_directory_is_an_error)
{
	bool thrown = false;

	try
	{
		loadConfigFile("/nonexistent.conf");
	}
	catch (const std::runtime_error &)
	{
		thrown = true;
	}
	CHECK(thrown);
	thrown = false;
	try
	{
		loadConfigFile("/tmp");
	}
	catch (const std::runtime_error &)
	{
		thrown = true;
	}
	CHECK(thrown);
}
