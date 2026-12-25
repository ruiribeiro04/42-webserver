#ifndef UPLOAD_HPP
#define UPLOAD_HPP

#include "config/ServerConfig.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"

Response storeUpload(const Request &request, const Location &location);

#endif
