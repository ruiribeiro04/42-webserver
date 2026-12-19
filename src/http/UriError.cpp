#include "http/UriError.hpp"

namespace webserv
{
namespace http
{

UriError::UriError(const std::string &message) : util::Error(message) {}

UriError::UriError(const UriError &other) : util::Error(other) {}

UriError &UriError::operator=(const UriError &other)
{
	util::Error::operator=(other);
	return *this;
}

UriError::~UriError() throw() {}

} // namespace http
} // namespace webserv
