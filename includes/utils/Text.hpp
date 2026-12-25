#ifndef TEXT_HPP
#define TEXT_HPP

#include <string>

std::string toString(unsigned long value);
std::string toLower(const std::string &text);

std::string trim(const std::string &text);

bool startsWith(const std::string &text, const std::string &prefix);

bool endsWith(const std::string &text, const std::string &suffix);
bool hasControlCharacter(const std::string &text);

bool parseNumber(const std::string &text, unsigned long base, unsigned long &result);

#endif
