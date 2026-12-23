#include "test_framework.hpp"
#include "ConfigError.hpp"
#include "ConfigLexer.hpp"
#include "Token.hpp"

#include <string>

TEST(config_lexer, words_braces_and_semicolons)
{
	ConfigLexer	lexer("server { listen 8080; }", "test.conf");
	Token		token = lexer.next();

	CHECK_EQ(TOKEN_WORD, token.type);
	CHECK_EQ(std::string("server"), token.value);
	CHECK_EQ(static_cast<std::size_t>(1), token.line);
	CHECK_EQ(static_cast<std::size_t>(1), token.column);

	token = lexer.next();
	CHECK_EQ(TOKEN_LBRACE, token.type);
	CHECK_EQ(std::string("{"), token.value);
	CHECK_EQ(static_cast<std::size_t>(8), token.column);

	token = lexer.next();
	CHECK_EQ(TOKEN_WORD, token.type);
	CHECK_EQ(std::string("listen"), token.value);
	CHECK_EQ(static_cast<std::size_t>(10), token.column);

	token = lexer.next();
	CHECK_EQ(TOKEN_WORD, token.type);
	CHECK_EQ(std::string("8080"), token.value);
	CHECK_EQ(static_cast<std::size_t>(17), token.column);

	token = lexer.next();
	CHECK_EQ(TOKEN_SEMICOLON, token.type);

	token = lexer.next();
	CHECK_EQ(TOKEN_RBRACE, token.type);

	token = lexer.next();
	CHECK_EQ(TOKEN_EOF, token.type);
	CHECK_EQ(std::string(""), token.value);

	token = lexer.next();
	CHECK_EQ(TOKEN_EOF, token.type);
}

TEST(config_lexer, comments_and_blank_lines)
{
	ConfigLexer	lexer("# leading comment\n\nserver\n{\n}\n# done\n",
			"test.conf");
	Token		token = lexer.next();

	CHECK_EQ(TOKEN_WORD, token.type);
	CHECK_EQ(std::string("server"), token.value);
	CHECK_EQ(static_cast<std::size_t>(3), token.line);
	CHECK_EQ(static_cast<std::size_t>(1), token.column);

	token = lexer.next();
	CHECK_EQ(TOKEN_LBRACE, token.type);
	CHECK_EQ(static_cast<std::size_t>(4), token.line);

	token = lexer.next();
	CHECK_EQ(TOKEN_RBRACE, token.type);
	CHECK_EQ(static_cast<std::size_t>(5), token.line);

	token = lexer.next();
	CHECK_EQ(TOKEN_EOF, token.type);
	CHECK_EQ(static_cast<std::size_t>(7), token.line);
}

TEST(config_lexer, carriage_returns_do_not_break_positions)
{
	ConfigLexer	lexer("server\r\n{\r\n}\r\n", "test.conf");

	CHECK_EQ(static_cast<std::size_t>(1), lexer.next().line);
	CHECK_EQ(static_cast<std::size_t>(2), lexer.next().line);
	CHECK_EQ(static_cast<std::size_t>(3), lexer.next().line);
	CHECK_EQ(TOKEN_EOF, lexer.next().type);
}

TEST(config_lexer, empty_input_is_eof)
{
	ConfigLexer	lexer("", "test.conf");
	const Token	token = lexer.next();

	CHECK_EQ(TOKEN_EOF, token.type);
	CHECK_EQ(static_cast<std::size_t>(1), token.line);
	CHECK_EQ(static_cast<std::size_t>(1), token.column);
}

TEST(config_lexer, quoted_words_keep_spaces)
{
	ConfigLexer	lexer("root \"www/site one\";", "test.conf");

	CHECK_EQ(std::string("root"), lexer.next().value);

	const Token	token = lexer.next();

	CHECK_EQ(TOKEN_WORD, token.type);
	CHECK_EQ(std::string("www/site one"), token.value);
	CHECK_EQ(static_cast<std::size_t>(1), token.line);
	CHECK_EQ(static_cast<std::size_t>(6), token.column);
	CHECK_EQ(TOKEN_SEMICOLON, lexer.next().type);
}

TEST(config_lexer, single_quotes_and_escapes)
{
	ConfigLexer	lexer("'a b' \"a\\\"b\" \"a\\\\b\"", "test.conf");

	CHECK_EQ(std::string("a b"), lexer.next().value);
	CHECK_EQ(std::string("a\"b"), lexer.next().value);
	CHECK_EQ(std::string("a\\b"), lexer.next().value);
	CHECK_EQ(TOKEN_EOF, lexer.next().type);
}

TEST(config_lexer, a_hash_inside_quotes_is_literal)
{
	ConfigLexer	lexer("\"a#b\"", "test.conf");

	CHECK_EQ(std::string("a#b"), lexer.next().value);
}

TEST(config_lexer, a_hash_after_a_word_starts_a_comment)
{
	ConfigLexer	lexer("foo # bar\nbaz", "test.conf");

	CHECK_EQ(std::string("foo"), lexer.next().value);
	CHECK_EQ(std::string("baz"), lexer.next().value);
	CHECK_EQ(static_cast<std::size_t>(2), lexer.next().line);
}

TEST(config_lexer, rejects_unterminated_quotes)
{
	ConfigLexer	unterminated("\"abc", "test.conf");

	CHECK_THROWS(unterminated.next(), ConfigError);
	ConfigLexer	newline("\"a\nb\"", "test.conf");

	CHECK_THROWS(newline.next(), ConfigError);
}

TEST(config_lexer, rejects_control_characters)
{
	const std::string	withNul("ab\0c", 4);
	ConfigLexer			word(withNul, "test.conf");

	CHECK_THROWS(word.next(), ConfigError);

	const std::string	quoted("\"a\0b\"", 5);
	ConfigLexer			inside(quoted, "test.conf");

	CHECK_THROWS(inside.next(), ConfigError);
}

TEST(config_lexer, token_type_names_are_readable)
{
	CHECK_EQ(std::string("word"),
		std::string(tokenTypeName(TOKEN_WORD)));
	CHECK_EQ(std::string("'{'"),
		std::string(tokenTypeName(TOKEN_LBRACE)));
	CHECK_EQ(std::string("'}'"),
		std::string(tokenTypeName(TOKEN_RBRACE)));
	CHECK_EQ(std::string("';'"),
		std::string(tokenTypeName(TOKEN_SEMICOLON)));
	CHECK_EQ(std::string("end of file"),
		std::string(tokenTypeName(TOKEN_EOF)));
}

TEST(config_lexer, handles_a_long_word)
{
	const std::string	value(10000, 'a');
	ConfigLexer			lexer(value, "test.conf");

	CHECK_EQ(value, lexer.next().value);
	CHECK_EQ(TOKEN_EOF, lexer.next().type);
}
