#ifndef WEBSERV_PERCENTCODEC_HPP
# define WEBSERV_PERCENTCODEC_HPP

# include <string>

// Percent-encoding helpers shared by the URI and the query string.
//
// decode() is used for path segments: '+' is a literal plus there.
// decodeQueryComponent() applies form semantics: '+' becomes a space.
// Both throw UriError on a malformed sequence.
class PercentCodec
{
public:
	static std::string	decode(const std::string &input);
	static std::string	decodeQueryComponent(const std::string &input);

	// Percent-encodes everything outside the RFC 3986 unreserved set.
	// encodePath() keeps '/' so a whole path can be encoded at once.
	static std::string	encode(const std::string &input);
	static std::string	encodePath(const std::string &input);

	// Rejects NUL, control characters and DEL after decoding. Used by both the
	// path and the query so a decoded payload cannot smuggle a NUL byte into a
	// filesystem call or a CGI argument.
	static void	ensureNoControlCharacters(const std::string &value);

private:
	PercentCodec(void);
	PercentCodec(const PercentCodec &other);
	PercentCodec &operator=(const PercentCodec &other);
};

#endif
