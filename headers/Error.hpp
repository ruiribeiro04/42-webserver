#ifndef WEBSERV_ERROR_HPP
# define WEBSERV_ERROR_HPP

# include <exception>
# include <string>

// Base of every error raised by the project. what() is stable: the message is
// owned by the exception, never a pointer into a temporary.
class Error : public std::exception
{
public:
	explicit Error(const std::string &message);
	Error(const Error &other);
	Error &operator=(const Error &other);
	virtual ~Error(void) throw();

	virtual const char *what(void) const throw();

private:
	std::string	_message;
};

// System-level failure. The caller passes the errno value explicitly so that
// the message and the number always describe the same failure.
class SystemError : public Error
{
public:
	SystemError(const std::string &context, int errorNumber);
	SystemError(const SystemError &other);
	SystemError &operator=(const SystemError &other);
	virtual ~SystemError(void) throw();

	int	errorNumber(void) const;

private:
	int	_errorNumber;
};

#endif
