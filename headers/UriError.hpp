#ifndef WEBSERV_URIERROR_HPP
# define WEBSERV_URIERROR_HPP

# include "Error.hpp"

# include <string>

// Raised when a request target cannot be decoded safely. The request parser
// turns this into a 400 response.
class UriError : public Error
{
public:
	explicit UriError(const std::string &message);
	UriError(const UriError &other);
	UriError &operator=(const UriError &other);
	virtual ~UriError(void) throw();
};

#endif
