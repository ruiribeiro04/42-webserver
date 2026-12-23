#ifndef WEBSERV_HTML_HPP
# define WEBSERV_HTML_HPP

# include <string>

// Minimal HTML escaping for generated pages (autoindex, error bodies). Only
// the five characters that can change markup are escaped; everything else is
// copied byte for byte so UTF-8 filenames survive.
class Html
{
public:
	static std::string	escape(const std::string &value);

private:
	Html(void);
	Html(const Html &other);
	Html &operator=(const Html &other);
};

#endif
