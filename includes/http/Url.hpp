#ifndef URL_HPP
#define URL_HPP

#include <string>

std::string percentDecode(const std::string &text);

std::string percentEncode(const std::string &text);

std::string normalizePath(const std::string &path);

#endif
