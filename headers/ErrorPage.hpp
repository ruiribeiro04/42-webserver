#ifndef WEBSERV_ERRORPAGE_HPP
# define WEBSERV_ERRORPAGE_HPP

# include <string>

// Maps an HTTP error status to a document path ("404 /errors/404.html").
class ErrorPage
{
public:
	ErrorPage(void);
	ErrorPage(int code, const std::string &path);
	ErrorPage(const ErrorPage &other);
	ErrorPage &operator=(const ErrorPage &other);
	~ErrorPage(void);

	int					code(void) const;
	const std::string	&path(void) const;

	static const int	MIN_CODE;
	static const int	MAX_CODE;

	static bool	isValidCode(int code);

private:
	int			_code;
	std::string	_path;
};

#endif
