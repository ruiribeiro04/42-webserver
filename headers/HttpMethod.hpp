#ifndef WEBSERV_HTTPMETHOD_HPP
# define WEBSERV_HTTPMETHOD_HPP

# include <string>

// HTTP methods as a bitmask, so a location can allow several methods with one
// integer and the response layer can build the Allow header from it.
class HttpMethod
{
public:
	static const int	GET;
	static const int	POST;
	static const int	DELETE;
	static const int	HEAD;
	static const int	PUT;
	static const int	PATCH;
	static const int	OPTIONS;

	static const int	DEFAULT_METHODS;

	// Case-sensitive, as in HTTP: "GET" is valid, "get" is not.
	// Unknown names return 0.
	static int			fromName(const std::string &name);

	// Name of a single-bit mask, or an empty string when the value is not
	// exactly one known method.
	static std::string	name(int method);

	// "GET, POST, DELETE", in a stable order; empty when methods is 0.
	static std::string	join(int methods);

	static bool	allows(int methods, int method);

private:
	HttpMethod(void);
	HttpMethod(const HttpMethod &other);
	HttpMethod &operator=(const HttpMethod &other);
};

#endif
