#ifndef WEBSERV_SERVERCONFIG_HPP
# define WEBSERV_SERVERCONFIG_HPP

# include <cstddef>
# include <map>
# include <string>
# include <vector>

# include "ErrorPage.hpp"
# include "Listen.hpp"
# include "Location.hpp"

// One resolved "server { ... }" block. Server-level directives act as the
// fallback for locations; matchLocation() returns a fully resolved Location
// (or the built-in server defaults when no prefix matches).
class ServerConfig
{
public:
	ServerConfig(void);
	ServerConfig(const std::vector<Listen> &listens,
		const std::vector<std::string> &serverNames,
		const std::string &root,
		const std::vector<std::string> &indexes, bool autoindex,
		int methods, const std::string &uploadStore,
		unsigned long clientMaxBodySize,
		const std::vector<ErrorPage> &errorPages,
		const std::vector<std::string> &cgiExtensions,
		const std::map<std::string, std::string> &cgiInterpreters,
		const std::string &defaultCgiInterpreter,
		const std::vector<Location> &locations);
	ServerConfig(const ServerConfig &other);
	ServerConfig &operator=(const ServerConfig &other);
	~ServerConfig(void);

	const std::vector<Listen>		&listens(void) const;
	const std::vector<std::string>	&serverNames(void) const;
	bool	hasServerName(const std::string &name) const;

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

	const std::vector<std::string>	&cgiExtensions(void) const;
	bool	cgiInterpreterForExtension(const std::string &extension,
			std::string &interpreter) const;
	bool	cgiInterpreterForPath(const std::string &path,
			std::string &interpreter) const;

	const std::vector<Location>	&locations(void) const;

	// Longest matching prefix. Always returns a valid reference: when no
	// location matches, the server defaults are returned as a Location with
	// an empty prefix.
	const Location	&matchLocation(const std::string &path) const;

private:
	Location	buildDefaultLocation(void) const;

	std::vector<Listen>			_listens;
	std::vector<std::string>	_serverNames;
	std::string					_root;
	std::vector<std::string>	_indexes;
	bool						_autoindex;
	int							_methods;
	std::string					_uploadStore;
	unsigned long				_clientMaxBodySize;
	std::vector<ErrorPage>		_errorPages;
	std::vector<std::string>	_cgiExtensions;
	std::map<std::string, std::string>	_cgiInterpreters;
	std::string					_defaultCgiInterpreter;
	std::vector<Location>		_locations;
	Location					_defaultLocation;
};

#endif
