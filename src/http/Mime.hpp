#ifndef WEBSERV_HTTP_MIME_HPP
# define WEBSERV_HTTP_MIME_HPP

# include <string>

namespace webserv
{
namespace http
{

// Extension to media type. The table is a function-local static, so the
// returned reference stays valid for the whole process.
class Mime
{
public:
	// Unknown or missing extension -> "application/octet-stream".
	static const std::string	&forPath(const std::string &path);

private:
	Mime();
};

} // namespace http
} // namespace webserv

#endif
