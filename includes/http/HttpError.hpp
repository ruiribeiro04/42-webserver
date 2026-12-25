#ifndef HTTPERROR_HPP
#define HTTPERROR_HPP

#include <exception>

const char *statusText(int status);

class HttpError : public std::exception
{
public:
	explicit HttpError(int status);
	virtual ~HttpError() throw();

	int status() const;
	virtual const char *what() const throw();

private:
	int _status;
};

#endif
