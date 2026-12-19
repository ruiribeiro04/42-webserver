#ifndef WEBSERV_HTTP_QUERY_HPP
# define WEBSERV_HTTP_QUERY_HPP

# include <string>
# include <utility>
# include <vector>

namespace webserv
{
namespace http
{

// application/x-www-form-urlencoded query string.
//
// Fields are split on '&' and each field on its first '='. Empty fields are
// ignored. Percent-encoding and '+' are decoded. Repeated keys keep every
// occurrence; get() returns the first one.
class Query
{
public:
	typedef std::pair<std::string, std::string>	Param;
	typedef std::vector<Param>					Params;

	explicit Query(const std::string &raw);

	bool	has(const std::string &name) const;

	// Copies the value of the first occurrence into `value`. Returns false and
	// leaves `value` untouched when the key is absent.
	bool	get(const std::string &name, std::string &value) const;

	const Params	&params() const;

private:
	Params	_params;
};

} // namespace http
} // namespace webserv

#endif
