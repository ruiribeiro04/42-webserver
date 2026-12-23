#define _POSIX_C_SOURCE 200809L

#include "Client.hpp"

# include <unistd.h>

const std::size_t	Client::HEAD_TIMEOUT_MS = 10000;
const std::size_t	Client::BODY_TIMEOUT_MS = 30000;
const std::size_t	Client::CGI_TIMEOUT_MS = 5000;
const std::size_t	Client::WRITE_TIMEOUT_MS = 10000;
const std::size_t	Client::MAX_INPUT = 16UL * 1024UL * 1024UL;

static const std::size_t	READ_CHUNK = 65536;
static const std::size_t	FILE_CHUNK = 65536;

Client::Client(void)
	: _socket(), _input(), _output(), _parser(), _state(CLOSED), _deadline(0),
	_server(NULL), _peer(), _keepAlive(false), _file(), _fileRemaining(0),
	_cgi(), _cgiHeadSent(false), _cgiPaused(false), _cgiHeadOnly(false),
	_cgiFraming(CGI_CHUNKED), _peerHost(), _localPort(0), _peerPort(0),
	_writeFailed(false), _inputLimitHit(false)
{
}

Client::~Client(void)
{
}

void	Client::open(Socket &socket, const ServerConfig *server,
	const std::string &peer, std::size_t now, const std::string &peerHost,
	int localPort, int peerPort)
{
	close();
	_socket.swap(socket);
	_server = server;
	_peer = peer;
	_peerHost = peerHost;
	_localPort = localPort;
	_peerPort = peerPort;
	setState(READING_REQUEST, now);
}

void	Client::close(void)
{
	_socket.close();
	_input.clear();
	_output.clear();
	_parser.reset();
	_state = CLOSED;
	_deadline = 0;
	_server = NULL;
	_peer.clear();
	_keepAlive = false;
	_file.close();
	_fileRemaining = 0;
	_cgi.stop();
	_cgiHeadSent = false;
	_cgiPaused = false;
	_cgiHeadOnly = false;
	_cgiFraming = CGI_CHUNKED;
	_peerHost.clear();
	_localPort = 0;
	_peerPort = 0;
	_writeFailed = false;
	_inputLimitHit = false;
}

bool	Client::isOpen(void) const
{
	return (_socket.valid());
}

int	Client::fd(void) const
{
	return (_socket.get());
}

bool	Client::readSocket(void)
{
	char	buffer[READ_CHUNK];

	if (!_socket.valid())
	{
		return (false);
	}
	const ssize_t	count = ::read(_socket.get(), buffer, sizeof(buffer));

	if (count <= 0)
	{
		return (false);
	}
	_input.append(buffer, static_cast<std::size_t>(count));
	if (_input.size() > MAX_INPUT)
	{
		_inputLimitHit = true;
		return (false);
	}
	return (true);
}

std::size_t	Client::flush(void)
{
	if (!_socket.valid() || _output.empty())
	{
		return (0);
	}
	const ssize_t	count = ::write(_socket.get(), _output.data(),
			_output.size());

	if (count <= 0)
	{
		// Zero cannot make progress with a non-empty queue, so both zero and
		// negative are fatal. No OS error value is inspected here.
		_output.clear();
		_writeFailed = true;
		return (0);
	}
	_output.consume(static_cast<std::size_t>(count));
	return (static_cast<std::size_t>(count));
}

bool	Client::writeFailed(void) const
{
	return (_writeFailed);
}

bool	Client::inputLimitHit(void) const
{
	return (_inputLimitHit);
}

Buffer	&Client::input(void)
{
	return (_input);
}

Buffer	&Client::output(void)
{
	return (_output);
}

RequestParser	&Client::parser(void)
{
	return (_parser);
}

bool	Client::keepAlive(void) const
{
	return (_keepAlive);
}

void	Client::setKeepAlive(bool keepAlive)
{
	_keepAlive = keepAlive;
}

void	Client::startFile(File &file, std::size_t remaining)
{
	_file.close();
	_file.swap(file);
	_fileRemaining = remaining;
	if (_fileRemaining == 0)
	{
		_file.close();
	}
}

bool	Client::hasFile(void) const
{
	return (_file.isOpen());
}

bool	Client::streamFile(std::size_t budget)
{
	char		buffer[FILE_CHUNK];
	std::size_t	want = budget < sizeof(buffer) ? budget : sizeof(buffer);

	if (!_file.isOpen() || _fileRemaining == 0 || want == 0)
	{
		return (false);
	}
	if (want > _fileRemaining)
	{
		want = _fileRemaining;
	}
	const std::size_t	count = _file.read(buffer, want);

	if (count == 0)
	{
		_file.close();
		_fileRemaining = 0;
		return (false);
	}
	_output.append(buffer, count);
	_fileRemaining -= count;
	if (_fileRemaining == 0)
	{
		_file.close();
		return (false);
	}
	return (true);
}

Client::State	Client::state(void) const
{
	return (_state);
}

void	Client::setState(State state, std::size_t now)
{
	_state = state;
	_deadline = state == CLOSED ? 0 : now + timeoutFor(state);
}

std::size_t	Client::deadline(void) const
{
	return (_deadline);
}

bool	Client::timedOut(std::size_t now) const
{
	return (_state != CLOSED && now >= _deadline);
}

const ServerConfig	*Client::server(void) const
{
	return (_server);
}

const std::string	&Client::peer(void) const
{
	return (_peer);
}

const std::string	&Client::peerHost(void) const
{
	return (_peerHost);
}

int	Client::peerPort(void) const
{
	return (_peerPort);
}

int	Client::localPort(void) const
{
	return (_localPort);
}

CgiHandler	&Client::cgi(void)
{
	return (_cgi);
}

bool	Client::cgiHeadSent(void) const
{
	return (_cgiHeadSent);
}

void	Client::setCgiHeadSent(bool sent)
{
	_cgiHeadSent = sent;
}

bool	Client::cgiPaused(void) const
{
	return (_cgiPaused);
}

void	Client::setCgiPaused(bool paused)
{
	_cgiPaused = paused;
}

bool	Client::cgiHeadOnly(void) const
{
	return (_cgiHeadOnly);
}

void	Client::setCgiHeadOnly(bool headOnly)
{
	_cgiHeadOnly = headOnly;
}

Client::CgiFraming	Client::cgiFraming(void) const
{
	return (_cgiFraming);
}

void	Client::setCgiFraming(CgiFraming framing)
{
	_cgiFraming = framing;
}

std::size_t	Client::timeoutFor(State state)
{
	if (state == WRITING || state == CLOSING)
	{
		return (WRITE_TIMEOUT_MS);
	}
	if (state == READING_BODY)
	{
		return (BODY_TIMEOUT_MS);
	}
	if (state == CGI_RUNNING)
	{
		return (CGI_TIMEOUT_MS);
	}
	if (state == READING_REQUEST)
	{
		return (HEAD_TIMEOUT_MS);
	}
	return (0);
}
