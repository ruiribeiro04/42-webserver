#ifndef PAGES_HPP
#define PAGES_HPP

#include "config/ServerConfig.hpp"
#include "http/Response.hpp"

#include <string>

Response makeErrorResponse(int status, const ServerConfig &server, const Location &location);

Response makeRedirectResponse(int status, const std::string &target);

Response makeListingResponse(const std::string &urlPath, const std::string &directory);

std::string escapeHtml(const std::string &text);

#endif
