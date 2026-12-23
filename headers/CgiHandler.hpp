#ifndef WEBSERV_CGIHANDLER_HPP
# define WEBSERV_CGIHANDLER_HPP

# include <cstddef>
# include <string>
# include <vector>

# include "CgiProcess.hpp"
# include "Headers.hpp"
# include "Location.hpp"
# include "Request.hpp"

// One CGI exchange: the child, the environment derived from the request, and
// the incremental parser for the script's header block.
//
// The handler never touches the client socket. Server polls the two pipe
// descriptors, pumps the request body into stdin and queues stdout as HTTP
// chunks; this class only turns bytes into (status, headers, body pieces).
class CgiHandler
{
public:
	static const std::size_t	MAX_HEADER_SIZE;

	CgiHandler(void);
	~CgiHandler(void);

	void	start(const Request &request, const Location &location,
			const std::string &scriptPath, const std::string &scriptName,
			const std::string &interpreter, const std::string &peerHost,
			int peerPort, int localPort);

	int		inputFd(void) const;
	int		outputFd(void) const;

	// Returns true while stdin should stay registered; it closes the pipe at
	// the end of the body or after a write failure.
	bool	pumpInput(void);

	// Reads stdout once. Returns false at EOF or on error. When it returns
	// true, `body` receives the payload bytes that followed the headers.
	bool	readOutput(std::string &body);

	bool	headersReady(void) const;
	bool	malformed(void) const;
	unsigned	status(void) const;
	const Headers	&headers(void) const;

	// A script may frame its own body with Content-Length. EOF remains the
	// delimiter when the field is absent (or when Transfer-Encoding was used).
	bool	hasContentLength(void) const;
	unsigned long	contentLength(void) const;
	unsigned long	contentRemaining(void) const;

	// EOF is not an error: readOutput returns false in both cases and these
	// flags tell the caller whether the exchange must be failed instead of
	// completed.
	bool	inputError(void) const;
	bool	outputError(void) const;

	void	stop(void);

private:
	CgiHandler(const CgiHandler &other);
	CgiHandler &operator=(const CgiHandler &other);

	void	parseHeaders(const std::string &block);
	void	buildEnvironment(const Request &request, const Location &location,
			const std::string &scriptPath, const std::string &scriptName,
			const std::string &peerHost, int peerPort, int localPort,
			std::vector<std::string> &environment) const;

	CgiProcess		_process;
	std::string		_headerBytes;
	Headers			_headers;
	bool			_headersReady;
	bool			_malformed;
	unsigned		_status;
	bool			_hasContentLength;
	unsigned long	_contentLength;
	unsigned long	_remaining;
};

#endif
