#ifndef WEBSERV_LOCATION_HPP
# define WEBSERV_LOCATION_HPP

# include <map>
# include <string>
# include <vector>

# include "ErrorPage.hpp"

// A resolved location: every server default it inherits has already been
// copied in by the parser, so the router never has to walk a parent chain.
// Instances are immutable once built.
class Location
{
public:
	static const char *const		DEFAULT_ROOT;
	static const char *const		DEFAULT_INDEX;
	static const unsigned long		DEFAULT_MAX_BODY;

	static std::vector<std::string>	defaultIndexes(void);

	Location(void);
	Location(const std::string &prefix, const std::string &root,
		const std::vector<std::string> &indexes, bool autoindex,
		int methods, const std::string &uploadStore,
		unsigned long clientMaxBodySize,
		const std::vector<ErrorPage> &errorPages, int redirectCode,
		const std::string &redirectTarget,
		const std::vector<std::string> &cgiExtensions,
		const std::map<std::string, std::string> &cgiInterpreters,
		const std::string &defaultCgiInterpreter);
	Location(const Location &other);
	Location &operator=(const Location &other);
	~Location(void);

	const std::string	&prefix(void) const;
	const std::string	&root(void) const;
	const std::vector<std::string>	&indexes(void) const;
	bool				autoindex(void) const;
	int					methods(void) const;
	bool				allowsMethod(int method) const;
	const std::string	&uploadStore(void) const;
	bool				hasUploadStore(void) const;
	unsigned long		clientMaxBodySize(void) const;

	const std::vector<ErrorPage>	&errorPages(void) const;
	bool	errorPage(int code, std::string &path) const;

	bool				hasRedirect(void) const;
	int					redirectCode(void) const;
	const std::string	&redirectTarget(void) const;

	const std::vector<std::string>	&cgiExtensions(void) const;
	bool	cgiInterpreterForExtension(const std::string &extension,
			std::string &interpreter) const;
	bool	cgiInterpreterForPath(const std::string &path,
			std::string &interpreter) const;

private:
	bool	matches(int methods, int method) const;
	bool	extensionOfPath(const std::string &path,
			std::string &extension) const;

	std::string						_prefix;
	std::string						_root;
	std::vector<std::string>		_indexes;
	bool							_autoindex;
	int								_methods;
	std::string						_uploadStore;
	unsigned long					_clientMaxBodySize;
	std::vector<ErrorPage>			_errorPages;
	int								_redirectCode;
	std::string						_redirectTarget;
	std::vector<std::string>		_cgiExtensions;
	std::map<std::string, std::string>	_cgiInterpreters;
	std::string						_defaultCgiInterpreter;
};

#endif
