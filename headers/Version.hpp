#ifndef WEBSERV_VERSION_HPP
# define WEBSERV_VERSION_HPP

// One version string for the Server header and SERVER_SOFTWARE. Keeping it in
// one place means the wire output and the CGI environment can never disagree.
class Version
{
public:
	static const char *const	STRING;

private:
	Version(void);
	Version(const Version &other);
	Version &operator=(const Version &other);
};

#endif
