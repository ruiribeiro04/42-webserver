#ifndef WEBSERV_STATICHANDLER_HPP
# define WEBSERV_STATICHANDLER_HPP

# include <string>

# include "File.hpp"
# include "Location.hpp"
# include "Request.hpp"
# include "Response.hpp"
# include "ServerConfig.hpp"

// Turns a parsed request plus its matched location into either a complete
// response or a file to stream. Phase 5 handles GET/HEAD static content,
// redirects, method rejection and directory handling; uploads, DELETE and CGI
// plug into the same Outcome contract in phases 6-7.
class StaticHandler
{
public:
	enum Outcome
	{
		COMPLETE = 0,	// response holds the whole reply
		STREAM			// response holds the head, file holds the payload
	};

	StaticHandler(void);
	StaticHandler(const StaticHandler &other);
	StaticHandler &operator=(const StaticHandler &other);
	~StaticHandler(void);

	Outcome	handle(const Request &request, const ServerConfig &server,
			const Location &location, Response &response, File &file) const;

private:
	Outcome	redirect(const Location &location, Response &response) const;
	Outcome	methodNotAllowed(const Request &request,
			const Location &location, Response &response) const;
	Outcome	serve(const Request &request, const ServerConfig &server,
			const Location &location, Response &response, File &file) const;
	Outcome	servePath(const Request &request, const ServerConfig &server,
			const Location &location, const std::string &path,
			Response &response, File &file) const;
	Outcome	serveDirectory(const Request &request, const ServerConfig &server,
			const Location &location, const std::string &path,
			Response &response, File &file) const;
	Outcome	listDirectory(const Request &request, const std::string &path,
			Response &response) const;
	Outcome	post(const Request &request, const ServerConfig &server,
			const Location &location, Response &response) const;
	Outcome	remove(const Request &request, const ServerConfig &server,
			const Location &location, Response &response) const;

	void	deliver(Response &response, const File &file,
			const std::string &path) const;
	void	error(const ServerConfig &server, const Location &location,
			unsigned status, Response &response) const;
	bool	loadErrorPage(const ServerConfig &server,
			const std::string &configured, std::string &body,
			std::string &contentType) const;
};

#endif
