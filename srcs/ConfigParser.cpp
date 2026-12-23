#include "ConfigParser.hpp"
#include "ConfigError.hpp"
#include "ConfigLexer.hpp"
#include "HttpMethod.hpp"
#include "Listen.hpp"
#include "Str.hpp"
#include "Token.hpp"

# include <cstddef>
# include <map>
# include <string>
# include <vector>

static const char *const		DEFAULT_ROOT = "www";
static const char *const		DEFAULT_INDEX = "index.html";
static const unsigned long		DEFAULT_MAX_BODY = 1024UL * 1024UL;
static const std::size_t		MAX_SERVER_NAME_LENGTH = 253;
static const int				REDIRECT_CODES[5] = {
	301, 302, 303, 307, 308
};

struct Settings
{
	bool						hasRoot;
	std::string					root;
	bool						hasIndexes;
	std::vector<std::string>	indexes;
	bool						hasAutoindex;
	bool						autoindex;
	bool						hasMethods;
	int							methods;
	bool						hasMaxBody;
	unsigned long				maxBody;
	bool						hasUploadStore;
	std::string					uploadStore;
	std::vector<ErrorPage>		errorPages;
	bool						hasCgiExtensions;
	std::vector<std::string>	cgiExtensions;
	std::map<std::string, std::string>	cgiInterpreters;
	bool						hasDefaultCgiInterpreter;
	std::string					defaultCgiInterpreter;

	Settings(void);
};

Settings::Settings(void)
	: hasRoot(false), root(), hasIndexes(false), indexes(),
	hasAutoindex(false), autoindex(false), hasMethods(false), methods(0),
	hasMaxBody(false), maxBody(0), hasUploadStore(false), uploadStore(),
	errorPages(), hasCgiExtensions(false), cgiExtensions(),
	cgiInterpreters(), hasDefaultCgiInterpreter(false),
	defaultCgiInterpreter()
{
}

struct Resolved
{
	std::string					root;
	std::vector<std::string>	indexes;
	bool						autoindex;
	int							methods;
	unsigned long				maxBody;
	std::string					uploadStore;
	std::vector<ErrorPage>		errorPages;
	std::vector<std::string>	cgiExtensions;
	std::map<std::string, std::string>	cgiInterpreters;
	std::string					defaultCgiInterpreter;

	Resolved(void);
};

Resolved::Resolved(void)
	: root(), indexes(), autoindex(false), methods(0), maxBody(0),
	uploadStore(), errorPages(), cgiExtensions(), cgiInterpreters(),
	defaultCgiInterpreter()
{
}

struct LocationBuilder
{
	std::string	prefix;
	Settings	settings;
	int			redirectCode;
	std::string	redirectTarget;
	std::size_t	line;
	std::size_t	column;

	LocationBuilder(void);
};

LocationBuilder::LocationBuilder(void)
	: prefix(), settings(), redirectCode(0), redirectTarget(), line(0),
	column(0)
{
}

struct ServerBuilder
{
	std::vector<Listen>				listens;
	std::vector<std::string>		names;
	Settings						settings;
	std::vector<LocationBuilder>	locations;
	std::size_t						line;
	std::size_t						column;

	ServerBuilder(void);
};

ServerBuilder::ServerBuilder(void)
	: listens(), names(), settings(), locations(), line(0), column(0)
{
}

struct SeenListen
{
	Listen		listen;
	std::size_t	line;
	std::size_t	column;

	SeenListen(void);
	SeenListen(const Listen &seen, std::size_t seenLine,
		std::size_t seenColumn);
};

SeenListen::SeenListen(void) : listen(), line(0), column(0)
{
}

SeenListen::SeenListen(const Listen &seen, std::size_t seenLine,
	std::size_t seenColumn)
	: listen(seen), line(seenLine), column(seenColumn)
{
}

static bool	hasControlCharacter(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte < 0x20U || byte == 0x7FU)
		{
			return (true);
		}
	}
	return (false);
}

static bool	contains(const std::vector<std::string> &values,
	const std::string &wanted)
{
	for (std::size_t index = 0; index < values.size(); ++index)
	{
		if (values[index] == wanted)
		{
			return (true);
		}
	}
	return (false);
}

static bool	hasParentSegment(const std::string &value)
{
	const std::vector<std::string>	parts = Str::split(value, '/');

	for (std::size_t index = 0; index < parts.size(); ++index)
	{
		if (parts[index] == "..")
		{
			return (true);
		}
	}
	return (false);
}

static bool	isRedirectCode(int code)
{
	for (std::size_t index = 0; index < 5; ++index)
	{
		if (REDIRECT_CODES[index] == code)
		{
			return (true);
		}
	}
	return (false);
}

static bool	isSameListen(const Listen &left, const Listen &right)
{
	return (left.host() == right.host() && left.port() == right.port());
}

static void	validateText(const std::string &file, const Token &token,
	const std::string &value, const std::string &what)
{
	if (value.empty())
	{
		throw ConfigError(file, token.line, token.column,
			what + " must not be empty");
	}
	if (hasControlCharacter(value))
	{
		throw ConfigError(file, token.line, token.column,
			what + " contains a control character");
	}
}

static void	validatePath(const std::string &file, const Token &token,
	const std::string &value, const std::string &what)
{
	validateText(file, token, value, what);
	if (hasParentSegment(value))
	{
		throw ConfigError(file, token.line, token.column,
			what + " must not contain '..' segments");
	}
}

static void	validateUri(const std::string &file, const Token &token,
	const std::string &value, const std::string &what)
{
	validateText(file, token, value, what);
	if (value[0] != '/')
	{
		throw ConfigError(file, token.line, token.column,
			what + " must start with '/'");
	}
	if (hasParentSegment(value))
	{
		throw ConfigError(file, token.line, token.column,
			what + " must not contain '..' segments");
	}
}

static void	validateIndex(const std::string &file, const Token &token,
	const std::string &value)
{
	validateText(file, token, value, "index entry");
	if (value == "." || value == ".."
		|| value.find('/') != std::string::npos)
	{
		throw ConfigError(file, token.line, token.column,
			"index entry must be a plain file name");
	}
}

static void	validateExtension(const std::string &file, const Token &token,
	const std::string &value)
{
	validateText(file, token, value, "CGI extension");
	if (value.size() < 2 || value[0] != '.'
		|| value.find('/') != std::string::npos
		|| value.find(' ') != std::string::npos)
	{
		throw ConfigError(file, token.line, token.column,
			"CGI extension must look like '.py'");
	}
}

static void	validateInterpreter(const std::string &file, const Token &token,
	const std::string &value)
{
	validateText(file, token, value, "CGI interpreter");
	if (value[0] != '/' || value.size() < 2)
	{
		throw ConfigError(file, token.line, token.column,
			"CGI interpreter must be an absolute path");
	}
}

static void	validateServerName(const std::string &file, const Token &token,
	const std::string &value)
{
	validateText(file, token, value, "server_name");
	if (value.size() > MAX_SERVER_NAME_LENGTH)
	{
		throw ConfigError(file, token.line, token.column,
			"server_name is too long");
	}
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if ((byte >= 'a' && byte <= 'z')
			|| (byte >= 'A' && byte <= 'Z')
			|| (byte >= '0' && byte <= '9'))
		{
			continue;
		}
		if (value[index] == '.' || value[index] == '-' || value[index] == '_'
			|| value[index] == '*')
		{
			continue;
		}
		throw ConfigError(file, token.line, token.column,
			"server_name contains an invalid character");
	}
}

static void	validateRedirectTarget(const std::string &file,
	const Token &token, const std::string &value)
{
	validateText(file, token, value, "redirect target");
	if (value[0] == '/')
	{
		return;
	}
	if (Str::startsWith(value, "http://")
		|| Str::startsWith(value, "https://"))
	{
		return;
	}
	throw ConfigError(file, token.line, token.column,
		"redirect target must be a path or an http(s) URL");
}

static void	requireArguments(const std::string &file, const Token &directive,
	const std::vector<Token> &arguments, std::size_t count)
{
	if (arguments.size() == count)
	{
		return;
	}

	std::string	message("directive '");

	message += directive.value;
	message += "' expects ";
	message += Str::fromUnsigned(static_cast<unsigned long>(count));
	message += count == 1 ? " argument" : " arguments";
	throw ConfigError(file, directive.line, directive.column, message);
}

static void	requireAtLeast(const std::string &file, const Token &directive,
	const std::vector<Token> &arguments, std::size_t count)
{
	if (arguments.size() >= count)
	{
		return;
	}

	std::string	message("directive '");

	message += directive.value;
	message += "' expects at least ";
	message += Str::fromUnsigned(static_cast<unsigned long>(count));
	message += " argument(s)";
	throw ConfigError(file, directive.line, directive.column, message);
}

static bool	parseBoolean(const std::string &file, const Token &token,
	bool &result)
{
	if (token.value == "on")
	{
		result = true;
		return (true);
	}
	if (token.value == "off")
	{
		result = false;
		return (true);
	}
	throw ConfigError(file, token.line, token.column,
		"expected 'on' or 'off'");
}

static bool	applySetting(Settings &settings, const std::string &file,
	const Token &directive, const std::vector<Token> &arguments)
{
	if (directive.value == "root")
	{
		requireArguments(file, directive, arguments, 1);
		if (settings.hasRoot)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'root' directive");
		}
		validatePath(file, arguments[0], arguments[0].value, "root");
		settings.root = arguments[0].value;
		settings.hasRoot = true;
		return (true);
	}
	if (directive.value == "index")
	{
		requireAtLeast(file, directive, arguments, 1);
		if (settings.hasIndexes)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'index' directive");
		}
		settings.indexes.clear();
		for (std::size_t index = 0; index < arguments.size(); ++index)
		{
			validateIndex(file, arguments[index], arguments[index].value);
			const std::string	&name = arguments[index].value;

			if (contains(settings.indexes, name))
			{
				throw ConfigError(file, arguments[index].line,
					arguments[index].column, "duplicate index entry");
			}
			settings.indexes.push_back(name);
		}
		settings.hasIndexes = true;
		return (true);
	}
	if (directive.value == "autoindex")
	{
		requireArguments(file, directive, arguments, 1);
		if (settings.hasAutoindex)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'autoindex' directive");
		}
		parseBoolean(file, arguments[0], settings.autoindex);
		settings.hasAutoindex = true;
		return (true);
	}
	if (directive.value == "allow_methods")
	{
		requireAtLeast(file, directive, arguments, 1);
		if (settings.hasMethods)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'allow_methods' directive");
		}
		for (std::size_t index = 0; index < arguments.size(); ++index)
		{
			const int	method = HttpMethod::fromName(
					arguments[index].value);

			if (method == 0)
			{
				throw ConfigError(file, arguments[index].line,
					arguments[index].column,
					"unknown HTTP method '" + arguments[index].value
					+ "'");
			}
			if ((settings.methods & method) != 0)
			{
				throw ConfigError(file, arguments[index].line,
					arguments[index].column, "duplicate HTTP method");
			}
			settings.methods |= method;
		}
		settings.hasMethods = true;
		return (true);
	}
	if (directive.value == "client_max_body_size")
	{
		requireArguments(file, directive, arguments, 1);
		if (settings.hasMaxBody)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'client_max_body_size' directive");
		}
		unsigned long	size = 0;

		if (!Str::parseSize(arguments[0].value, size))
		{
			throw ConfigError(file, arguments[0].line,
				arguments[0].column, "invalid size");
		}
		settings.maxBody = size;
		settings.hasMaxBody = true;
		return (true);
	}
	if (directive.value == "upload_store")
	{
		requireArguments(file, directive, arguments, 1);
		if (settings.hasUploadStore)
		{
			throw ConfigError(file, directive.line, directive.column,
				"duplicate 'upload_store' directive");
		}
		validatePath(file, arguments[0], arguments[0].value, "upload_store");
		settings.uploadStore = arguments[0].value;
		settings.hasUploadStore = true;
		return (true);
	}
	if (directive.value == "error_page")
	{
		requireArguments(file, directive, arguments, 2);

		unsigned long	code = 0;

		if (!Str::parseUnsigned(arguments[0].value, code)
			|| code > static_cast<unsigned long>(ErrorPage::MAX_CODE)
			|| code < static_cast<unsigned long>(ErrorPage::MIN_CODE))
		{
			throw ConfigError(file, arguments[0].line,
				arguments[0].column, "invalid error_page status");
		}
		validateUri(file, arguments[1], arguments[1].value,
			"error_page path");
		for (std::size_t index = 0; index < settings.errorPages.size();
			++index)
		{
			if (settings.errorPages[index].code()
				== static_cast<int>(code))
			{
				throw ConfigError(file, arguments[0].line,
					arguments[0].column,
					"duplicate error_page status");
			}
		}
		settings.errorPages.push_back(ErrorPage(static_cast<int>(code),
				arguments[1].value));
		return (true);
	}
	if (directive.value == "cgi_ext")
	{
		requireAtLeast(file, directive, arguments, 1);
		for (std::size_t index = 0; index < arguments.size(); ++index)
		{
			validateExtension(file, arguments[index],
				arguments[index].value);
			const std::string	extension =
				Str::toLowerAscii(arguments[index].value);

			if (contains(settings.cgiExtensions, extension))
			{
				throw ConfigError(file, arguments[index].line,
					arguments[index].column,
					"duplicate CGI extension");
			}
			settings.cgiExtensions.push_back(extension);
		}
		settings.hasCgiExtensions = true;
		return (true);
	}
	if (directive.value == "cgi_path")
	{
		requireAtLeast(file, directive, arguments, 1);
		if (arguments.size() > 2)
		{
			throw ConfigError(file, directive.line, directive.column,
				"directive 'cgi_path' expects 1 or 2 arguments");
		}
		if (arguments.size() == 1)
		{
			if (settings.hasDefaultCgiInterpreter)
			{
				throw ConfigError(file, directive.line,
					directive.column,
					"duplicate default cgi_path");
			}
			validateInterpreter(file, arguments[0],
				arguments[0].value);
			settings.defaultCgiInterpreter = arguments[0].value;
			settings.hasDefaultCgiInterpreter = true;
			return (true);
		}
		validateExtension(file, arguments[0], arguments[0].value);
		validateInterpreter(file, arguments[1], arguments[1].value);
		const std::string	extension =
			Str::toLowerAscii(arguments[0].value);

		if (settings.cgiInterpreters.find(extension)
			!= settings.cgiInterpreters.end())
		{
			throw ConfigError(file, arguments[0].line,
				arguments[0].column,
				"duplicate cgi_path for this extension");
		}
		settings.cgiInterpreters[extension] = arguments[1].value;
		return (true);
	}
	return (false);
}

static std::vector<std::string>	defaultIndexes(void)
{
	std::vector<std::string>	indexes;

	indexes.push_back(DEFAULT_INDEX);
	return (indexes);
}

static void	mergeErrorPages(std::vector<ErrorPage> &base,
	const std::vector<ErrorPage> &overrides)
{
	for (std::size_t index = 0; index < overrides.size(); ++index)
	{
		bool	replaced = false;

		for (std::size_t position = 0; position < base.size(); ++position)
		{
			if (base[position].code() == overrides[index].code())
			{
				base[position] = overrides[index];
				replaced = true;
				break;
			}
		}
		if (!replaced)
		{
			base.push_back(overrides[index]);
		}
	}
}

static Resolved	resolve(const Settings &own, const Resolved *parent)
{
	Resolved	result;

	if (own.hasRoot)
	{
		result.root = own.root;
	}
	else if (parent != NULL)
	{
		result.root = parent->root;
	}
	else
	{
		result.root = DEFAULT_ROOT;
	}

	if (own.hasIndexes)
	{
		result.indexes = own.indexes;
	}
	else if (parent != NULL)
	{
		result.indexes = parent->indexes;
	}
	else
	{
		result.indexes = defaultIndexes();
	}

	if (own.hasAutoindex)
	{
		result.autoindex = own.autoindex;
	}
	else if (parent != NULL)
	{
		result.autoindex = parent->autoindex;
	}

	if (own.hasMethods)
	{
		result.methods = own.methods;
	}
	else if (parent != NULL)
	{
		result.methods = parent->methods;
	}
	else
	{
		result.methods = HttpMethod::DEFAULT_METHODS;
	}

	if (own.hasMaxBody)
	{
		result.maxBody = own.maxBody;
	}
	else if (parent != NULL)
	{
		result.maxBody = parent->maxBody;
	}
	else
	{
		result.maxBody = DEFAULT_MAX_BODY;
	}

	if (own.hasUploadStore)
	{
		result.uploadStore = own.uploadStore;
	}
	else if (parent != NULL)
	{
		result.uploadStore = parent->uploadStore;
	}

	if (parent != NULL)
	{
		result.errorPages = parent->errorPages;
		result.cgiInterpreters = parent->cgiInterpreters;
		result.defaultCgiInterpreter = parent->defaultCgiInterpreter;
	}
	mergeErrorPages(result.errorPages, own.errorPages);

	if (own.hasCgiExtensions)
	{
		result.cgiExtensions = own.cgiExtensions;
	}
	else if (parent != NULL)
	{
		result.cgiExtensions = parent->cgiExtensions;
	}

	std::map<std::string, std::string>::const_iterator	it =
		own.cgiInterpreters.begin();

	while (it != own.cgiInterpreters.end())
	{
		result.cgiInterpreters[it->first] = it->second;
		++it;
	}
	if (own.hasDefaultCgiInterpreter)
	{
		result.defaultCgiInterpreter = own.defaultCgiInterpreter;
	}
	return (result);
}

static void	validateResolved(const std::string &file, std::size_t line,
	std::size_t column, const Resolved &resolved)
{
	if (resolved.cgiExtensions.empty())
	{
		if (!resolved.cgiInterpreters.empty()
			|| !resolved.defaultCgiInterpreter.empty())
		{
			throw ConfigError(file, line, column,
				"cgi_path requires at least one cgi_ext");
		}
		return;
	}
	for (std::size_t index = 0; index < resolved.cgiExtensions.size();
		++index)
	{
		const std::string	&extension = resolved.cgiExtensions[index];

		if (resolved.cgiInterpreters.find(extension)
			!= resolved.cgiInterpreters.end()
			|| !resolved.defaultCgiInterpreter.empty())
		{
			continue;
		}
		throw ConfigError(file, line, column,
			"no interpreter for CGI extension '" + extension + "'");
	}
}

class ConfigParserState
{
public:
	ConfigParserState(const std::string &text, const std::string &file);
	~ConfigParserState(void);

	Config	run(void);

private:
	ConfigParserState(void);
	ConfigParserState(const ConfigParserState &other);
	ConfigParserState &operator=(const ConfigParserState &other);

	ConfigError	error(const Token &token,
			const std::string &reason) const;
	Token	expect(TokenType type, const std::string &what);
	std::vector<Token>	readArguments(void);

	void	parseServer(std::vector<ServerBuilder> &servers,
			const Token &keyword);
	void	parseServerDirective(ServerBuilder &server,
			const Token &directive);
	void	parseServerNames(ServerBuilder &server, const Token &directive,
			const std::vector<Token> &arguments);
	void	addListen(ServerBuilder &server, const Token &directive,
			const std::vector<Token> &arguments);
	void	parseLocation(ServerBuilder &server, const Token &directive);
	void	parseLocationDirective(LocationBuilder &location,
			const Token &directive);
	void	parseReturn(LocationBuilder &location, const Token &directive,
			const std::vector<Token> &arguments);

	Config	build(const std::vector<ServerBuilder> &servers) const;

	std::string					_file;
	ConfigLexer					_lexer;
	std::vector<SeenListen>		_seenListens;
};

ConfigParserState::ConfigParserState(const std::string &text,
	const std::string &file)
	: _file(file), _lexer(text, file), _seenListens()
{
}

ConfigParserState::~ConfigParserState(void)
{
}

ConfigError	ConfigParserState::error(const Token &token,
	const std::string &reason) const
{
	return (ConfigError(_file, token.line, token.column, reason));
}

Token	ConfigParserState::expect(TokenType type, const std::string &what)
{
	const Token	token = _lexer.next();

	if (token.type != type)
	{
		throw error(token, "expected " + what + ", got "
			+ tokenTypeName(token.type));
	}
	return (token);
}

std::vector<Token>	ConfigParserState::readArguments(void)
{
	std::vector<Token>	arguments;

	for (;;)
	{
		const Token	token = _lexer.next();

		if (token.type == TOKEN_SEMICOLON)
		{
			return (arguments);
		}
		if (token.type == TOKEN_EOF)
		{
			throw error(token, "missing ';' after a directive");
		}
		if (token.type != TOKEN_WORD)
		{
			throw error(token, "expected an argument or ';', got "
				+ std::string(tokenTypeName(token.type)));
		}
		arguments.push_back(token);
	}
}

Config	ConfigParserState::run(void)
{
	std::vector<ServerBuilder>	servers;
	Token						token = _lexer.next();

	while (token.type != TOKEN_EOF)
	{
		if (!token.isWord("server"))
		{
			throw error(token, "expected 'server'");
		}
		parseServer(servers, token);
		token = _lexer.next();
	}
	if (servers.empty())
	{
		throw ConfigError(_file, 1, 1, "configuration has no server block");
	}
	return (build(servers));
}

void	ConfigParserState::parseServer(std::vector<ServerBuilder> &servers,
	const Token &keyword)
{
	ServerBuilder	server;

	server.line = keyword.line;
	server.column = keyword.column;
	expect(TOKEN_LBRACE, "'{' after 'server'");
	for (;;)
	{
		const Token	directive = _lexer.next();

		if (directive.type == TOKEN_RBRACE)
		{
			break;
		}
		if (directive.type == TOKEN_EOF)
		{
			throw ConfigError(_file, keyword.line, keyword.column,
				"unterminated server block");
		}
		if (directive.type != TOKEN_WORD)
		{
			throw error(directive, "expected a directive or '}'");
		}
		parseServerDirective(server, directive);
	}
	servers.push_back(server);
}

void	ConfigParserState::parseServerDirective(ServerBuilder &server,
	const Token &directive)
{
	if (directive.value == "location")
	{
		parseLocation(server, directive);
		return;
	}

	const std::vector<Token>	arguments = readArguments();

	if (directive.value == "listen")
	{
		addListen(server, directive, arguments);
		return;
	}
	if (directive.value == "server_name")
	{
		parseServerNames(server, directive, arguments);
		return;
	}
	if (directive.value == "return")
	{
		throw error(directive,
			"'return' is only allowed inside a location");
	}
	if (applySetting(server.settings, _file, directive, arguments))
	{
		return;
	}
	throw error(directive, "unknown directive '" + directive.value + "'");
}

void	ConfigParserState::parseServerNames(ServerBuilder &server,
	const Token &directive, const std::vector<Token> &arguments)
{
	requireAtLeast(_file, directive, arguments, 1);
	for (std::size_t index = 0; index < arguments.size(); ++index)
	{
		validateServerName(_file, arguments[index], arguments[index].value);
		const std::string	name =
			Str::toLowerAscii(arguments[index].value);

		if (contains(server.names, name))
		{
			throw ConfigError(_file, arguments[index].line,
				arguments[index].column, "duplicate server_name");
		}
		server.names.push_back(name);
	}
}

void	ConfigParserState::addListen(ServerBuilder &server,
	const Token &directive, const std::vector<Token> &arguments)
{
	requireArguments(_file, directive, arguments, 1);
	const Listen	listen = Listen::parse(arguments[0].value, _file,
			arguments[0].line, arguments[0].column);

	for (std::size_t index = 0; index < _seenListens.size(); ++index)
	{
		if (isSameListen(_seenListens[index].listen, listen))
		{
			throw ConfigError(_file, arguments[0].line,
				arguments[0].column,
				"duplicate listen " + listen.toString());
		}
	}
	_seenListens.push_back(SeenListen(listen, arguments[0].line,
			arguments[0].column));
	server.listens.push_back(listen);
}

void	ConfigParserState::parseLocation(ServerBuilder &server,
	const Token &directive)
{
	(void)directive;
	const Token	prefix = _lexer.next();

	if (prefix.type != TOKEN_WORD)
	{
		throw error(prefix, "expected a location prefix");
	}
	validateUri(_file, prefix, prefix.value, "location prefix");
	for (std::size_t index = 0; index < server.locations.size(); ++index)
	{
		if (server.locations[index].prefix == prefix.value)
		{
			throw ConfigError(_file, prefix.line, prefix.column,
				"duplicate location '" + prefix.value + "'");
		}
	}
	expect(TOKEN_LBRACE, "'{' after the location prefix");

	LocationBuilder	location;

	location.prefix = prefix.value;
	location.line = prefix.line;
	location.column = prefix.column;
	for (;;)
	{
		const Token	inner = _lexer.next();

		if (inner.type == TOKEN_RBRACE)
		{
			break;
		}
		if (inner.type == TOKEN_EOF)
		{
			throw ConfigError(_file, prefix.line, prefix.column,
				"unterminated location block");
		}
		if (inner.type != TOKEN_WORD)
		{
			throw error(inner, "expected a directive or '}'");
		}
		parseLocationDirective(location, inner);
	}
	server.locations.push_back(location);
}

void	ConfigParserState::parseLocationDirective(LocationBuilder &location,
	const Token &directive)
{
	if (directive.value == "location")
	{
		throw error(directive, "nested locations are not supported");
	}

	const std::vector<Token>	arguments = readArguments();

	if (directive.value == "return")
	{
		parseReturn(location, directive, arguments);
		return;
	}
	if (directive.value == "listen" || directive.value == "server_name")
	{
		throw error(directive, "directive '" + directive.value
			+ "' is not allowed inside a location");
	}
	if (applySetting(location.settings, _file, directive, arguments))
	{
		return;
	}
	throw error(directive, "unknown directive '" + directive.value + "'");
}

void	ConfigParserState::parseReturn(LocationBuilder &location,
	const Token &directive, const std::vector<Token> &arguments)
{
	requireArguments(_file, directive, arguments, 2);
	if (location.redirectCode != 0)
	{
		throw error(directive, "duplicate 'return' directive");
	}

	unsigned long	code = 0;

	if (!Str::parseUnsigned(arguments[0].value, code)
		|| code > static_cast<unsigned long>(ErrorPage::MAX_CODE))
	{
		throw ConfigError(_file, arguments[0].line, arguments[0].column,
			"invalid redirect status");
	}
	if (!isRedirectCode(static_cast<int>(code)))
	{
		throw ConfigError(_file, arguments[0].line, arguments[0].column,
			"return status must be 301, 302, 303, 307 or 308");
	}
	validateRedirectTarget(_file, arguments[1], arguments[1].value);
	location.redirectCode = static_cast<int>(code);
	location.redirectTarget = arguments[1].value;
}

Config	ConfigParserState::build(const std::vector<ServerBuilder> &servers)
	const
{
	std::vector<ServerConfig>	built;

	for (std::size_t index = 0; index < servers.size(); ++index)
	{
		const ServerBuilder	&server = servers[index];

		if (server.listens.empty())
		{
			throw ConfigError(_file, server.line, server.column,
				"server block has no listen directive");
		}

		const Resolved	serverValues = resolve(server.settings, NULL);

		validateResolved(_file, server.line, server.column, serverValues);

		std::vector<Location>	locations;

		for (std::size_t position = 0; position < server.locations.size();
			++position)
		{
			const LocationBuilder	&source = server.locations[position];
			const Resolved	values = resolve(source.settings,
					&serverValues);

			validateResolved(_file, source.line, source.column, values);
			locations.push_back(Location(source.prefix, values.root,
					values.indexes, values.autoindex, values.methods,
					values.uploadStore, values.maxBody,
					values.errorPages, source.redirectCode,
					source.redirectTarget, values.cgiExtensions,
					values.cgiInterpreters,
					values.defaultCgiInterpreter));
		}
		built.push_back(ServerConfig(server.listens, server.names,
				serverValues.root, serverValues.indexes,
				serverValues.autoindex, serverValues.methods,
				serverValues.uploadStore, serverValues.maxBody,
				serverValues.errorPages, serverValues.cgiExtensions,
				serverValues.cgiInterpreters,
				serverValues.defaultCgiInterpreter, locations));
	}
	return (Config(built));
}

Config	ConfigParser::parse(const std::string &text, const std::string &file)
{
	ConfigParserState	parser(text, file);

	return (parser.run());
}
