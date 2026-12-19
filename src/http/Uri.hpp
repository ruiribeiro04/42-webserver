#ifndef WEBSERV_HTTP_URI_HPP
# define WEBSERV_HTTP_URI_HPP

# include <string>
# include <vector>

namespace webserv
{
namespace http
{

// Origin-form request target ("/path?query"), decoded and normalised.
//
// Security invariant: the raw path is split on '/' *before* percent-decoding,
// so an encoded slash ("%2f") can never introduce a new separator. Decoded
// segments that are "." are dropped, ".." is rejected outright (decision
// D-13), and control characters are refused.
//
// Throws UriError for anything that is not an absolute path or that cannot be
// decoded safely.
class Uri
{
public:
	explicit Uri(const std::string &target);

	// Decoded, normalised path. Keeps a trailing slash when the client sent
	// one (except for the root path, which is always "/").
	const std::string	&path() const;
	const std::string	&query() const;
	bool				hasQuery() const;
	bool				endsWithSlash() const;

	const std::vector<std::string>	&segments() const;

private:
	std::string					_path;
	std::string					_query;
	bool						_hasQuery;
	bool						_endsWithSlash;
	std::vector<std::string>	_segments;
};

} // namespace http
} // namespace webserv

#endif
