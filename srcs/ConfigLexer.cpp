#include "ConfigLexer.hpp"
#include "ConfigError.hpp"

static bool	isBlank(char character)
{
	return (character == ' ' || character == '\t' || character == '\r'
		|| character == '\n');
}

static bool	isControl(char character)
{
	const unsigned char	byte = static_cast<unsigned char>(character);

	return (byte < 0x20U || byte == 0x7FU);
}

static bool	isWordStop(char character)
{
	return (isBlank(character) || character == '{' || character == '}'
		|| character == ';' || character == '"' || character == '\'');
}

ConfigLexer::ConfigLexer(const std::string &text, const std::string &file)
	: _text(text), _file(file), _index(0), _line(1), _column(1)
{
}

ConfigLexer::ConfigLexer(const ConfigLexer &other)
	: _text(other._text), _file(other._file), _index(other._index),
	_line(other._line), _column(other._column)
{
}

ConfigLexer &ConfigLexer::operator=(const ConfigLexer &other)
{
	if (this != &other)
	{
		_text = other._text;
		_file = other._file;
		_index = other._index;
		_line = other._line;
		_column = other._column;
	}
	return (*this);
}

ConfigLexer::~ConfigLexer(void)
{
}

const std::string	&ConfigLexer::file(void) const
{
	return (_file);
}

bool	ConfigLexer::atEnd(void) const
{
	return (_index >= _text.size());
}

char	ConfigLexer::current(void) const
{
	return (_text[_index]);
}

void	ConfigLexer::advance(void)
{
	if (_text[_index] == '\n')
	{
		++_line;
		_column = 1;
	}
	else
	{
		++_column;
	}
	++_index;
}

void	ConfigLexer::skipBlanksAndComments(void)
{
	for (;;)
	{
		while (!atEnd() && isBlank(current()))
		{
			advance();
		}
		if (!atEnd() && current() == '#')
		{
			while (!atEnd() && current() != '\n')
			{
				advance();
			}
			continue;
		}
		break;
	}
}

Token	ConfigLexer::readPunctuation(TokenType type, std::size_t line,
	std::size_t column)
{
	const char	character = current();

	advance();
	return (Token(type, std::string(1, character), line, column));
}

Token	ConfigLexer::readWord(void)
{
	const std::size_t	line = _line;
	const std::size_t	column = _column;
	std::string			value;

	while (!atEnd() && !isWordStop(current()))
	{
		if (isControl(current()))
		{
			throw ConfigError(_file, _line, _column,
				"control character in a directive or argument");
		}
		value.push_back(current());
		advance();
	}
	if (value.empty())
	{
		throw ConfigError(_file, line, column, "unexpected character");
	}
	return (Token(TOKEN_WORD, value, line, column));
}

Token	ConfigLexer::readQuoted(void)
{
	const char			quote = current();
	const std::size_t	line = _line;
	const std::size_t	column = _column;
	std::string			value;

	advance();
	while (!atEnd())
	{
		if (current() == quote)
		{
			advance();
			return (Token(TOKEN_WORD, value, line, column));
		}
		if (current() == '\n' || current() == '\r')
		{
			throw ConfigError(_file, line, column,
				"unterminated quoted string");
		}
		if (current() == '\\')
		{
			advance();
			if (atEnd())
			{
				throw ConfigError(_file, line, column,
					"unterminated quoted string");
			}
			if (isControl(current()))
			{
				throw ConfigError(_file, _line, _column,
					"control character in a quoted string");
			}
			value.push_back(current());
			advance();
			continue;
		}
		if (isControl(current()))
		{
			throw ConfigError(_file, _line, _column,
				"control character in a quoted string");
		}
		value.push_back(current());
		advance();
	}
	throw ConfigError(_file, line, column, "unterminated quoted string");
}

Token	ConfigLexer::next(void)
{
	skipBlanksAndComments();
	if (atEnd())
	{
		return (Token(TOKEN_EOF, "", _line, _column));
	}
	if (current() == '{')
	{
		return (readPunctuation(TOKEN_LBRACE, _line, _column));
	}
	if (current() == '}')
	{
		return (readPunctuation(TOKEN_RBRACE, _line, _column));
	}
	if (current() == ';')
	{
		return (readPunctuation(TOKEN_SEMICOLON, _line, _column));
	}
	if (current() == '"' || current() == '\'')
	{
		return (readQuoted());
	}
	return (readWord());
}
