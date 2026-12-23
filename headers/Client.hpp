#ifndef WEBSERV_CLIENT_HPP
# define WEBSERV_CLIENT_HPP

# include <cstddef>
# include <string>

# include "Buffer.hpp"
# include "CgiHandler.hpp"
# include "File.hpp"
# include "RequestParser.hpp"
# include "Socket.hpp"

class ServerConfig;

// One accepted connection: it owns its socket and both buffers. The event
// loop only asks it to read, write and report its deadline.
//
// A Client is a reusable slot. Server keeps a fixed array of them, so there is
// no per-connection allocation for the object itself and close() returns the
// slot to its pristine state. Buffers grow only as bytes arrive.
class Client
{
public:
	enum State
	{
		READING_REQUEST = 0,
		READING_BODY,
		CGI_RUNNING,
		WRITING,
		CLOSING,
		CLOSED
	};

	// How the body produced by a CGI is framed on the wire. LENGTH is used
	// when the script supplied Content-Length, CHUNKED for HTTP/1.1 without
	// one, and RAW (EOF-delimited, close) for HTTP/1.0 without one.
	enum CgiFraming
	{
		CGI_CHUNKED = 0,
		CGI_LENGTH,
		CGI_RAW
	};

	static const std::size_t	HEAD_TIMEOUT_MS;
	static const std::size_t	BODY_TIMEOUT_MS;
	static const std::size_t	CGI_TIMEOUT_MS;
	static const std::size_t	WRITE_TIMEOUT_MS;
	static const std::size_t	MAX_INPUT;

	Client(void);
	~Client(void);

	// Takes ownership of `socket` (which is left invalid) and starts the
	// header deadline. The configuration pointer may be NULL in tests.
	void	open(Socket &socket, const ServerConfig *server,
			const std::string &peer, std::size_t now,
			const std::string &peerHost = "", int localPort = 0,
			int peerPort = 0);
	void	close(void);

	bool	isOpen(void) const;
	int		fd(void) const;

	// Reads once, only when poll() reported the socket readable. Returns false
	// on EOF, on any read failure and when the input cap is reached; the caller
	// closes the connection.
	bool	readSocket(void);

	// Writes once, only when poll() reported the socket writable. Returns the
	// number of bytes sent. A fatal write error drops the queued output and
	// sets writeFailed(); the caller must close the connection.
	std::size_t	flush(void);
	bool		writeFailed(void) const;
	bool		inputLimitHit(void) const;

	Buffer	&input(void);
	Buffer	&output(void);

	// Incremental parser for the request currently being read. reset() is
	// called by the owner when the connection goes back to reading.
	RequestParser	&parser(void);

	// Whether the response now being written may be followed by another
	// request on this connection.
	bool	keepAlive(void) const;
	void	setKeepAlive(bool keepAlive);

	// Streamed payload: `remaining` bytes of `file` (swapped in) still have
	// to be sent. streamFile() queues at most `budget` bytes and returns false
	// when the payload is exhausted.
	void	startFile(File &file, std::size_t remaining);
	bool	hasFile(void) const;
	bool	streamFile(std::size_t budget);

	// CGI exchange state. The handler owns the child and its pipes.
	CgiHandler	&cgi(void);
	bool	cgiHeadSent(void) const;
	void	setCgiHeadSent(bool sent);
	bool	cgiPaused(void) const;
	void	setCgiPaused(bool paused);
	bool	cgiHeadOnly(void) const;
	void	setCgiHeadOnly(bool headOnly);

	CgiFraming	cgiFraming(void) const;
	void		setCgiFraming(CgiFraming framing);

	State	state(void) const;
	void	setState(State state, std::size_t now);

	std::size_t	deadline(void) const;
	bool	timedOut(std::size_t now) const;

	const ServerConfig	*server(void) const;
	const std::string	&peer(void) const;
	const std::string	&peerHost(void) const;
	int					peerPort(void) const;
	int					localPort(void) const;

private:
	Client(const Client &other);
	Client &operator=(const Client &other);

	static std::size_t	timeoutFor(State state);

	Socket				_socket;
	Buffer				_input;
	Buffer				_output;
	RequestParser		_parser;
	State				_state;
	std::size_t			_deadline;
	const ServerConfig	*_server;
	std::string			_peer;
	bool				_keepAlive;
	File				_file;
	std::size_t			_fileRemaining;
	CgiHandler			_cgi;
	bool				_cgiHeadSent;
	bool				_cgiPaused;
	bool				_cgiHeadOnly;
	CgiFraming			_cgiFraming;
	std::string			_peerHost;
	int					_localPort;
	int					_peerPort;
	bool				_writeFailed;
	bool				_inputLimitHit;
};

#endif
