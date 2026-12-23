#ifndef WEBSERV_HEADERS_HPP
# define WEBSERV_HEADERS_HPP

# include <cstddef>
# include <string>
# include <utility>
# include <vector>

// Ordered header fields of a request or a response. Names are
// case-insensitive, as HTTP requires; values are stored exactly as received
// (minus surrounding OWS). Duplicate fields are kept, so the parser can apply
// the per-field rules.
class Headers
{
public:
	typedef std::pair<std::string, std::string>	Field;

	Headers(void);
	Headers(const Headers &other);
	Headers &operator=(const Headers &other);
	~Headers(void);

	void	add(const std::string &name, const std::string &value);

	// Replaces every occurrence of `name` with one field holding `value`.
	// Used by the response builder so a header is never emitted twice.
	void	set(const std::string &name, const std::string &value);

	std::size_t	size(void) const;
	bool		empty(void) const;

	const std::string	&nameAt(std::size_t index) const;
	const std::string	&valueAt(std::size_t index) const;

	bool		has(const std::string &name) const;
	std::size_t	count(const std::string &name) const;

	// Copies the first occurrence into `value`. Returns false and leaves
	// `value` untouched when the field is absent.
	bool	get(const std::string &name, std::string &value) const;

	const std::vector<Field>	&fields(void) const;

private:
	const Field	&fieldAt(std::size_t index) const;

	std::vector<Field>	_fields;
};

#endif
