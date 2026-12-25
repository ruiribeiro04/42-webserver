#ifndef FILESYSTEM_HPP
#define FILESYSTEM_HPP

#include <string>

bool fileExists(const std::string &path);
bool isDirectory(const std::string &path);
bool isRegularFile(const std::string &path);

std::string joinPath(const std::string &directory, const std::string &name);

std::string directoryOf(const std::string &path);

std::string fileNameOf(const std::string &path);

std::string extensionOf(const std::string &path);

#endif
