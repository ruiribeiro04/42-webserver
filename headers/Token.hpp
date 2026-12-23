#ifndef WEBSERV_TOKEN_HPP
# define WEBSERV_TOKEN_HPP

# include <cstddef>
# include <string>

enum TokenType
{
	TOKEN_WORD,
	TOKEN_LBRACE,
	TOKEN_RBRACE,
	TOKEN_SEMICOLON,
	TOKEN_EOF
};

// One lexical unit of a configuration file. The position is the start of the
// token (1-based line and column), which is what error messages report.
struct Token
{
	TokenType	type;
	std::string	value;
	std::size_t	line;
	std::size_t	column;

	Token(void);
	Token(TokenType tokenType, const std::string &tokenValue,
		std::size_t tokenLine, std::size_t tokenColumn);
	Token(const Token &other);
	Token &operator=(const Token &other);
	~Token(void);

	bool	isWord(const std::string &word) const;
	bool	isPunctuation(void) const;
};

const char	*tokenTypeName(TokenType type);

#endif
