#ifndef WEBSERV_LISTEN_HPP
# define WEBSERV_LISTEN_HPP

# include <cstddef>
# include <string>

// One "listen host:port" endpoint. IPv6 addresses must be bracketed, e.g.
// "[::1]:8080"; a bare port means 0.0.0.0.
class Listen
{
public:
	Listen(void);
	Listen(const std::string &host, int port);
	Listen(const Listen &other);
	Listen &operator=(const Listen &other);
	~Listen(void);

	const std::string	&host(void) const;
	int					port(void) const;
	std::string			toString(void) const;

	static const std::size_t	MAX_HOST_LENGTH;
	static const int			MIN_PORT;
	static const int			MAX_PORT;

	// Throws ConfigError with the given position on malformed input.
	static Listen	parse(const std::string &value, const std::string &file,
			std::size_t line, std::size_t column);

private:
	std::string	_host;
	int			_port;
};

#endif
