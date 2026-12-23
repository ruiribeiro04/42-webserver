#include "Token.hpp"

Token::Token(void)
	: type(TOKEN_EOF), value(), line(0), column(0)
{
}

Token::Token(TokenType tokenType, const std::string &tokenValue,
	std::size_t tokenLine, std::size_t tokenColumn)
	: type(tokenType), value(tokenValue), line(tokenLine),
	column(tokenColumn)
{
}

Token::Token(const Token &other)
	: type(other.type), value(other.value), line(other.line),
	column(other.column)
{
}

Token &Token::operator=(const Token &other)
{
	if (this != &other)
	{
		type = other.type;
		value = other.value;
		line = other.line;
		column = other.column;
	}
	return (*this);
}

Token::~Token(void)
{
}

bool	Token::isWord(const std::string &word) const
{
	return (type == TOKEN_WORD && value == word);
}

bool	Token::isPunctuation(void) const
{
	return (type == TOKEN_LBRACE || type == TOKEN_RBRACE
		|| type == TOKEN_SEMICOLON);
}

const char	*tokenTypeName(TokenType type)
{
	switch (type)
	{
	case TOKEN_WORD:
		return ("word");
	case TOKEN_LBRACE:
		return ("'{'");
	case TOKEN_RBRACE:
		return ("'}'");
	case TOKEN_SEMICOLON:
		return ("';'");
	case TOKEN_EOF:
		return ("end of file");
	}
	return ("unknown token");
}
