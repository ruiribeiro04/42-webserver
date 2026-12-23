#ifndef WEBSERV_CONFIGLEXER_HPP
# define WEBSERV_CONFIGLEXER_HPP

# include <cstddef>
# include <string>

# include "Token.hpp"

// Turns configuration text into tokens.
//
// The accepted syntax is the documented nginx subset: words, braces,
// semicolons, '#' comments to end of line, and single- or double-quoted words.
// A backslash inside a quoted word escapes the next character. Control
// characters are rejected: they can only confuse error messages and paths.
class ConfigLexer
{
public:
	ConfigLexer(const std::string &text, const std::string &file);
	ConfigLexer(const ConfigLexer &other);
	ConfigLexer &operator=(const ConfigLexer &other);
	~ConfigLexer(void);

	// EOF is sticky: calling next() after it keeps returning TOKEN_EOF.
	Token	next(void);

	const std::string	&file(void) const;

private:
	ConfigLexer(void);

	void	skipBlanksAndComments(void);
	Token	readWord(void);
	Token	readQuoted(void);
	Token	readPunctuation(TokenType type, std::size_t line,
			std::size_t column);
	bool	atEnd(void) const;
	char	current(void) const;
	void	advance(void);

	std::string	_text;
	std::string	_file;
	std::size_t	_index;
	std::size_t	_line;
	std::size_t	_column;
};

#endif
