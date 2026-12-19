#ifndef WEBSERV_HTTP_URIERROR_HPP
# define WEBSERV_HTTP_URIERROR_HPP

# include "util/Error.hpp"

# include <string>

namespace webserv
{
namespace http
{

// Raised when a request target cannot be decoded safely. The request parser
// turns this into a 400 response.
class UriError : public util::Error
{
public:
	explicit UriError(const std::string &message);
	UriError(const UriError &other);
	UriError &operator=(const UriError &other);
	virtual ~UriError() throw();
};

} // namespace http
} // namespace webserv

#endif
