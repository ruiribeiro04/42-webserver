#ifndef CONFIGTOKENS_HPP
#define CONFIGTOKENS_HPP

#include <cstddef>
#include <string>
#include <vector>

struct Directive
{
	std::string name;
	std::vector<std::string> values;
};

class ConfigTokens
{
public:
	explicit ConfigTokens(const std::string &text);

	bool atEnd() const;
	bool nextIs(const std::string &text) const;
	int currentLine() const;

	void expect(const std::string &text);
	std::string takeWord();
	Directive takeDirective();
	void skipBlock();

	std::size_t position() const;
	void goTo(std::size_t position);

private:
	struct Token
	{
		std::string text;
		int line;
	};

	void add(const std::string &text, int line);
	const std::string &next() const;
	bool nextIsWord() const;

	std::vector<Token> _tokens;
	std::size_t _position;
	int _currentLine;
};

#endif
