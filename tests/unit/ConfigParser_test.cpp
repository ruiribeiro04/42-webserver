#include "test_framework.hpp"
#include "Config.hpp"
#include "ConfigError.hpp"
#include "Error.hpp"
#include "HttpMethod.hpp"
#include "Str.hpp"

#include <cstddef>
#include <string>
#include <vector>

static Config	load(const std::string &text)
{
	return (Config::loadFromString(text, "test.conf"));
}

TEST(config_parser, minimal_server_applies_defaults)
{
	const Config		config = load("server { listen 8080; }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(static_cast<std::size_t>(1), config.size());
	CHECK_EQ(static_cast<std::size_t>(1), server.listens().size());
	CHECK_EQ(std::string("0.0.0.0"), server.listens()[0].host());
	CHECK_EQ(8080, server.listens()[0].port());
	CHECK_EQ(std::string("www"), server.root());
	CHECK_EQ(static_cast<std::size_t>(1), server.indexes().size());
	CHECK_EQ(std::string("index.html"), server.indexes()[0]);
	CHECK(!server.autoindex());
	CHECK_EQ(HttpMethod::DEFAULT_METHODS, server.methods());
	CHECK(server.allowsMethod(HttpMethod::GET));
	CHECK(server.allowsMethod(HttpMethod::POST));
	CHECK(server.allowsMethod(HttpMethod::DELETE));
	CHECK(server.allowsMethod(HttpMethod::HEAD));
	CHECK_EQ(static_cast<unsigned long>(1048576),
		server.clientMaxBodySize());
	CHECK(!server.hasUploadStore());
	CHECK_EQ(static_cast<std::size_t>(0), server.locations().size());
}

TEST(config_parser, listen_forms_and_to_string)
{
	const Config		config = load("server {"
			" listen 127.0.0.1:8080;"
			" listen [::1]:8081;"
			" listen 8082;"
			" }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(static_cast<std::size_t>(3), server.listens().size());
	CHECK_EQ(std::string("127.0.0.1"), server.listens()[0].host());
	CHECK_EQ(8080, server.listens()[0].port());
	CHECK_EQ(std::string("127.0.0.1:8080"),
		server.listens()[0].toString());
	CHECK_EQ(std::string("::1"), server.listens()[1].host());
	CHECK_EQ(std::string("[::1]:8081"),
		server.listens()[1].toString());
	CHECK_EQ(std::string("0.0.0.0"), server.listens()[2].host());
	CHECK_EQ(8082, server.listens()[2].port());
}

TEST(config_parser, rejects_malformed_listens)
{
	const char *const	values[] = {
		"0", "65536", "abc", "127.0.0.1:", "::1:80", "[]:80",
		"[::1]", "[::1]8080", "127.0.0.1:80x"
	};

	for (std::size_t index = 0; index < 9; ++index)
	{
		const std::string	text = "server { listen " + std::string(values[index])
				+ "; }";

		CHECK_THROWS(load(text), ConfigError);
	}
}

TEST(config_parser, rejects_duplicate_listens_everywhere)
{
	CHECK_THROWS(load("server { listen 8080; listen 8080; }"), ConfigError);
	CHECK_THROWS(load("server { listen 0.0.0.0:8080; }"
		"server { listen 0.0.0.0:8080; }"), ConfigError);
	CHECK_EQ(static_cast<std::size_t>(2),
		load("server { listen 8080; } server { listen 8081; }").size());
}

TEST(config_parser, multiple_servers_keep_their_order)
{
	const Config	config = load("server { listen 8080; server_name one; }"
			"server { listen 8081; server_name two; }");

	CHECK_EQ(static_cast<std::size_t>(2), config.size());
	CHECK_EQ(8080, config.serverAt(0).listens()[0].port());
	CHECK_EQ(8081, config.serverAt(1).listens()[0].port());
	CHECK(config.serverAt(0).hasServerName("one"));
	CHECK(config.serverAt(1).hasServerName("two"));
}

TEST(config_parser, server_names_are_normalised_and_validated)
{
	const Config		config = load("server { listen 8080;"
			" server_name Example.Local WWW.Example.Local; }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(static_cast<std::size_t>(2), server.serverNames().size());
	CHECK_EQ(std::string("example.local"), server.serverNames()[0]);
	CHECK(server.hasServerName("EXAMPLE.LOCAL"));
	CHECK(server.hasServerName("www.example.local"));
	CHECK(!server.hasServerName("other.local"));

	CHECK_THROWS(load("server { listen 8080;"
		" server_name Example.Local example.local; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; server_name bad/name; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; server_name \"\"; }"),
		ConfigError);
}

TEST(config_parser, root_index_and_autoindex)
{
	const Config		config = load("server { listen 8080;"
			" root www/site;"
			" index Home.HTML other.html;"
			" autoindex on;"
			" }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(std::string("www/site"), server.root());
	CHECK_EQ(static_cast<std::size_t>(2), server.indexes().size());
	CHECK_EQ(std::string("Home.HTML"), server.indexes()[0]);
	CHECK_EQ(std::string("other.html"), server.indexes()[1]);
	CHECK(server.autoindex());
}

TEST(config_parser, methods_and_body_size)
{
	const Config		config = load("server { listen 8080;"
			" allow_methods GET HEAD;"
			" client_max_body_size 10m;"
			" }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(HttpMethod::GET | HttpMethod::HEAD, server.methods());
	CHECK(server.allowsMethod(HttpMethod::GET));
	CHECK(!server.allowsMethod(HttpMethod::POST));
	CHECK_EQ(static_cast<unsigned long>(10UL * 1024UL * 1024UL),
		server.clientMaxBodySize());

	const Config		zeroConfig = load("server { listen 8080;"
			" client_max_body_size 0; }");
	const ServerConfig	&zero = zeroConfig.serverAt(0);

	CHECK_EQ(static_cast<unsigned long>(0), zero.clientMaxBodySize());
}

TEST(config_parser, rejects_invalid_values)
{
	CHECK_THROWS(load("server { listen 8080; allow_methods get; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; allow_methods BREW; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; allow_methods GET GET; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; client_max_body_size 1x; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; autoindex maybe; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; index a/b.html; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; index .; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; index a.html a.html; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; root ../secret; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; root \"\"; }"),
		ConfigError);
}

TEST(config_parser, rejects_duplicate_scalar_directives)
{
	CHECK_THROWS(load("server { listen 8080; root a; root b; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; index a; index b; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; autoindex on; autoindex off; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; allow_methods GET;"
		" allow_methods POST; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" client_max_body_size 1m; client_max_body_size 2m; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" upload_store a; upload_store b; }"), ConfigError);
}

TEST(config_parser, error_pages_merge_across_levels)
{
	const Config		config = load("server { listen 8080;"
			" error_page 404 /server-404.html;"
			" error_page 500 /server-500.html;"
			" location / {"
			"  error_page 404 /location-404.html;"
			"  error_page 403 /location-403.html;"
			" }"
			" }");
	const ServerConfig	&server = config.serverAt(0);
	const Location		&location = server.locations()[0];
	std::string			path;

	CHECK(server.errorPage(404, path));
	CHECK_EQ(std::string("/server-404.html"), path);
	CHECK(location.errorPage(404, path));
	CHECK_EQ(std::string("/location-404.html"), path);
	CHECK(location.errorPage(500, path));
	CHECK_EQ(std::string("/server-500.html"), path);
	CHECK(location.errorPage(403, path));
	CHECK_EQ(std::string("/location-403.html"), path);
	CHECK(!location.errorPage(401, path));
}

TEST(config_parser, rejects_invalid_error_pages)
{
	CHECK_THROWS(load("server { listen 8080; error_page 399 /e.html; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; error_page 600 /e.html; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; error_page 404 e.html; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" error_page 404 /a.html; error_page 404 /b.html; }"),
		ConfigError);
}

static const char *const	LOCATION_CONFIG =
	"server {"
	" listen 127.0.0.1:8080;"
	" root www;"
	" index home.html;"
	" client_max_body_size 2m;"
	" location / { autoindex on; }"
	" location /api { index api.html; allow_methods GET POST; }"
	" location /api/v1 { client_max_body_size 2k; }"
	" location /old { return 302 /new; }"
	"}";

TEST(config_parser, locations_inherit_and_override)
{
	const Config		config = load(LOCATION_CONFIG);
	const ServerConfig	&server = config.serverAt(0);
	const Location		&root = server.locations()[0];
	const Location		&api = server.locations()[1];
	const Location		&v1 = server.locations()[2];

	CHECK_EQ(static_cast<std::size_t>(4), server.locations().size());
	CHECK_EQ(std::string("/"), root.prefix());
	CHECK_EQ(std::string("www"), root.root());
	CHECK(root.autoindex());
	CHECK_EQ(std::string("home.html"), root.indexes()[0]);
	CHECK_EQ(HttpMethod::DEFAULT_METHODS, root.methods());

	CHECK_EQ(std::string("api.html"), api.indexes()[0]);
	CHECK_EQ(HttpMethod::GET | HttpMethod::POST, api.methods());
	CHECK(!api.autoindex());
	CHECK_EQ(static_cast<unsigned long>(2UL * 1024UL * 1024UL),
		api.clientMaxBodySize());

	CHECK_EQ(static_cast<unsigned long>(2048), v1.clientMaxBodySize());
	CHECK_EQ(std::string("home.html"), v1.indexes()[0]);
}

TEST(config_parser, locations_match_the_longest_prefix)
{
	const Config		config = load(LOCATION_CONFIG);
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(std::string("/api/v1"), server.matchLocation("/api/v1").prefix());
	CHECK_EQ(std::string("/api/v1"),
		server.matchLocation("/api/v1/users").prefix());
	CHECK_EQ(std::string("/api"), server.matchLocation("/api").prefix());
	CHECK_EQ(std::string("/api"),
		server.matchLocation("/api/users/1").prefix());
	CHECK_EQ(std::string("/api"), server.matchLocation("/apix").prefix());
	CHECK_EQ(std::string("/"), server.matchLocation("/index.html").prefix());
	CHECK_EQ(std::string("/"), server.matchLocation("/nothing").prefix());
}

TEST(config_parser, unmatched_locations_use_server_defaults)
{
	const Config		config = load("server {"
			" listen 127.0.0.1:8080;"
			" root www;"
			" index home.html;"
			" client_max_body_size 2m;"
			" location /api { index api.html; }"
			"}");
	const ServerConfig	&server = config.serverAt(0);
	const Location		&fallback = server.matchLocation("/nothing");

	CHECK_EQ(std::string("www"), fallback.root());
	CHECK_EQ(std::string("home.html"), fallback.indexes()[0]);
	CHECK(!fallback.autoindex());
	CHECK_EQ(HttpMethod::DEFAULT_METHODS, fallback.methods());
	CHECK_EQ(static_cast<unsigned long>(2UL * 1024UL * 1024UL),
		fallback.clientMaxBodySize());
}

TEST(config_parser, redirects_are_validated)
{
	const Config		config = load(LOCATION_CONFIG);
	const ServerConfig	&server = config.serverAt(0);
	const Location		&redirect = server.matchLocation("/old/file");

	CHECK(redirect.hasRedirect());
	CHECK_EQ(302, redirect.redirectCode());
	CHECK_EQ(std::string("/new"), redirect.redirectTarget());
	CHECK(!server.matchLocation("/").hasRedirect());

	CHECK_THROWS(load("server { listen 8080;"
		" location /a { return 200 /b; } }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" location /a { return 301; } }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" location /a { return 301 relative; } }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" location /a { return 301 /b; return 302 /c; } }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; return 301 /b; }"),
		ConfigError);
}

TEST(config_parser, cgi_extensions_and_interpreters)
{
	const Config		config = load("server {"
			" listen 8080;"
			" cgi_ext .py .php;"
			" cgi_path .py /usr/bin/python3;"
			" cgi_path .php /usr/bin/php-cgi;"
			" location /cgi {"
			"  cgi_ext .pl;"
			"  cgi_path /usr/bin/perl;"
			" }"
			"}");
	const ServerConfig	&server = config.serverAt(0);
	const Location		&cgi = server.matchLocation("/cgi/run.pl");
	std::string			interpreter;

	CHECK_EQ(static_cast<std::size_t>(2), server.cgiExtensions().size());
	CHECK(server.cgiInterpreterForPath("/run.py", interpreter));
	CHECK_EQ(std::string("/usr/bin/python3"), interpreter);
	CHECK(server.cgiInterpreterForPath("/run.PHP", interpreter));
	CHECK_EQ(std::string("/usr/bin/php-cgi"), interpreter);
	CHECK(server.cgiInterpreterForPath("/dir/run.py", interpreter));
	CHECK(!server.cgiInterpreterForPath("/dir.py/run", interpreter));
	CHECK(!server.cgiInterpreterForPath("/run.txt", interpreter));
	CHECK(!server.cgiInterpreterForPath("/run", interpreter));

	CHECK_EQ(std::string("/cgi"), cgi.prefix());
	CHECK_EQ(static_cast<std::size_t>(1), cgi.cgiExtensions().size());
	CHECK_EQ(std::string(".pl"), cgi.cgiExtensions()[0]);
	CHECK(cgi.cgiInterpreterForPath("/cgi/run.pl", interpreter));
	CHECK_EQ(std::string("/usr/bin/perl"), interpreter);
	CHECK(!cgi.cgiInterpreterForPath("/cgi/run.py", interpreter));
}

TEST(config_parser, rejects_invalid_cgi_configuration)
{
	CHECK_THROWS(load("server { listen 8080; cgi_ext .py; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" cgi_path /usr/bin/python3; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; cgi_ext py;"
		" cgi_path /usr/bin/python3; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; cgi_ext .py;"
		" cgi_path python3; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; cgi_ext .py .py;"
		" cgi_path /usr/bin/python3; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; cgi_ext .py;"
		" cgi_path .py /usr/bin/python3;"
		" cgi_path .py /usr/bin/python3; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; cgi_ext .py;"
		" cgi_path .php /usr/bin/php-cgi; }"), ConfigError);
}

TEST(config_parser, accepts_quoted_paths_with_spaces)
{
	const Config		config = load("server { listen 8080;"
			" root \"www/my site\"; }");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(std::string("www/my site"), server.root());
}

TEST(config_parser, comments_are_ignored)
{
	const Config		config = load(
			"# full line comment\n"
			"server { # trailing comment\n"
			" listen 8080; # another\n"
			" root www; # done\n"
			"}\n");
	const ServerConfig	&server = config.serverAt(0);

	CHECK_EQ(8080, server.listens()[0].port());
	CHECK_EQ(std::string("www"), server.root());
}

TEST(config_parser, rejects_syntax_errors)
{
	CHECK_THROWS(load(""), ConfigError);
	CHECK_THROWS(load("# only a comment\n"), ConfigError);
	CHECK_THROWS(load("server"), ConfigError);
	CHECK_THROWS(load("server {"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"), ConfigError);
	CHECK_THROWS(load("server { listen 8080 }"), ConfigError);
	CHECK_THROWS(load("server { listen; }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080 8081; }"), ConfigError);
	CHECK_THROWS(load("server { unknown value; }"), ConfigError);
	CHECK_THROWS(load("location / { }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080;"
		" location /a { location /b { } } }"), ConfigError);
	CHECK_THROWS(load("server { listen 8080; listen 8080; }"),
		ConfigError);
	CHECK_THROWS(load("server { listen 8080; location /a { root www;"),
		ConfigError);
}

TEST(config_parser, rejects_control_characters_in_text)
{
	std::string	text("server { listen 8080; root www");

	text.push_back('\0');
	text += "; }";
	CHECK_THROWS(load(text), ConfigError);
}

TEST(config_parser, handles_a_long_root_and_many_locations)
{
	const std::string	longRoot(10000, 'r');
	const Config		longConfig = load("server { listen 8080; root "
			+ longRoot + "; }");
	const ServerConfig	&server = longConfig.serverAt(0);

	CHECK_EQ(longRoot, server.root());

	std::string	text("server { listen 8080;");

	for (std::size_t index = 0; index < 200; ++index)
	{
		text += " location /p";
		text += Str::fromUnsigned(static_cast<unsigned long>(index));
		text += " { }";
	}
	text += " }";

	const Config		manyConfig = load(text);
	const ServerConfig	&many = manyConfig.serverAt(0);

	CHECK_EQ(static_cast<std::size_t>(200), many.locations().size());
	CHECK_EQ(std::string("/p199"),
		many.matchLocation("/p199/file").prefix());
}

TEST(config_parser, accessors_are_bounds_checked)
{
	const Config	empty;

	CHECK_THROWS(empty.serverAt(0), Error);

	const Config	one = load("server { listen 8080; }");

	CHECK_THROWS(one.serverAt(1), Error);
}

TEST(config_parser, configs_are_copyable)
{
	const Config	original = load("server { listen 8080; root www; }");
	const Config	copied(original);
	Config			assigned;

	assigned = original;
	CHECK_EQ(static_cast<std::size_t>(1), copied.size());
	CHECK_EQ(std::string("www"), copied.serverAt(0).root());
	CHECK_EQ(static_cast<std::size_t>(1), assigned.size());
	CHECK_EQ(std::string("www"), assigned.serverAt(0).root());

	const ServerConfig	serverCopy(original.serverAt(0));

	CHECK_EQ(8080, serverCopy.listens()[0].port());
}

TEST(config_parser, default_constructed_models_are_usable)
{
	const ServerConfig	server;
	const Location		location = server.matchLocation("/anything");

	CHECK_EQ(static_cast<std::size_t>(0), server.listens().size());
	CHECK_EQ(std::string("www"), server.root());
	CHECK_EQ(std::string(""), location.prefix());
}
