#include "config/ConfigTokens.hpp"

#include <algorithm>
#include <stdexcept>

static const char *const BLANKS = " \t\r\n";
static const char *const SYMBOLS = "{};";
static const char *const WORD_END = " \t\r\n{};#";

static bool isOneOf(char character, const std::string &characters)
{
	return characters.find(character) != std::string::npos;
}

ConfigTokens::ConfigTokens(const std::string &text) : _position(0), _currentLine(1)
{
	int line = 1;
	std::size_t i = 0;

	while (i < text.size())
	{
		std::size_t end = i + 1;

		if (text[i] == '\n')
			++line;
		if (text[i] == '#')
			end = std::min(text.find('\n', i), text.size());
		else if (!isOneOf(text[i], BLANKS))
		{
			if (!isOneOf(text[i], SYMBOLS))
				end = std::min(text.find_first_of(WORD_END, i), text.size());
			add(text.substr(i, end - i), line);
		}
		i = end;
	}
	add("", line);
}

void ConfigTokens::add(const std::string &text, int line)
{
	Token token;

	token.text = text;
	token.line = line;
	_tokens.push_back(token);
}

const std::string &ConfigTokens::next() const
{
	return _tokens[_position].text;
}

bool ConfigTokens::atEnd() const
{
	return next().empty();
}

bool ConfigTokens::nextIs(const std::string &text) const
{
	return next() == text;
}

bool ConfigTokens::nextIsWord() const
{
	return !atEnd() && !isOneOf(next()[0], SYMBOLS);
}

int ConfigTokens::currentLine() const
{
	return _currentLine;
}

std::size_t ConfigTokens::position() const
{
	return _position;
}

void ConfigTokens::goTo(std::size_t position)
{
	_position = position;
}

void ConfigTokens::expect(const std::string &text)
{
	_currentLine = _tokens[_position].line;
	if (!nextIs(text))
		throw std::runtime_error("expected '" + text + "' but found '" + next() + "'");
	++_position;
}

std::string ConfigTokens::takeWord()
{
	_currentLine = _tokens[_position].line;
	if (!nextIsWord())
		throw std::runtime_error("expected a word but found '" + next() + "'");
	return _tokens[_position++].text;
}

Directive ConfigTokens::takeDirective()
{
	Directive directive;

	directive.name = takeWord();
	while (nextIsWord())
	{
		if (next().find_first_of("\"'") != std::string::npos)
			throw std::runtime_error("quotes are not supported");
		directive.values.push_back(_tokens[_position++].text);
	}
	if (!nextIs(";"))
		throw std::runtime_error("missing ';' after '" + directive.name + "'");
	++_position;
	return directive;
}

void ConfigTokens::skipBlock()
{
	_currentLine = _tokens[_position].line;
	while (!nextIs("}"))
	{
		if (atEnd())
			throw std::runtime_error("block without '}'");
		++_position;
	}
	++_position;
}
