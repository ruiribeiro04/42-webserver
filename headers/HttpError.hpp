#ifndef WEBSERV_HTTPERROR_HPP
# define WEBSERV_HTTPERROR_HPP

# include <string>

# include "Error.hpp"

// A protocol error that maps to an HTTP status. The parser throws it and the
// server turns it into a response; the message is for logs and tests, the
// status is what goes on the wire.
class HttpError : public Error
{
public:
	HttpError(unsigned status, const std::string &reason);
	HttpError(const HttpError &other);
	HttpError &operator=(const HttpError &other);
	virtual ~HttpError(void) throw();

	unsigned	status(void) const;

private:
	HttpError(void);

	unsigned	_status;
};

#endif
