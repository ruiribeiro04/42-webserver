#define _POSIX_C_SOURCE 200809L

#include "CgiProcess.hpp"
#include "Error.hpp"
#include "Str.hpp"

# include <cerrno>
# include <cstddef>
# include <string>
# include <vector>

# include <fcntl.h>
# include <signal.h>
# include <sys/types.h>
# include <sys/wait.h>
# include <unistd.h>

static const std::size_t	WRITE_CHUNK = 65536;
static const std::size_t	READ_CHUNK = 65536;

static void	setNonBlocking(int fd)
{
	const int	flags = ::fcntl(fd, F_GETFL, 0);

	if (flags >= 0)
	{
		(void)::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	}
}

// Every descriptor owned by the server is opened with FD_CLOEXEC. The four
// pipe ends inherit the flag across fork(), so execve() closes them; dup2()
// into stdin/stdout clears it on the two descriptors the script needs.
static void	setCloseOnExec(int fd)
{
	const int	flags = ::fcntl(fd, F_GETFD, 0);

	if (flags < 0 || ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0)
	{
		throw SystemError("fcntl(F_SETFD)", errno);
	}
}

CgiProcess::CgiProcess(void)
	: _pid(-1), _input(-1), _output(-1), _body(), _offset(0),
	_reaped(false), _inputError(false), _outputError(false)
{
}

CgiProcess::~CgiProcess(void)
{
	terminate();
}

void	CgiProcess::start(const std::string &interpreter,
	const std::string &scriptPath,
	const std::vector<std::string> &environment, const std::string &body)
{
	int	inputPipe[2];
	int	outputPipe[2];

	// Defensive: starting over a live exchange must not leak its child or
	// pipes. Server already closes the slot first.
	terminate();

	if (::pipe(inputPipe) != 0)
	{
		throw SystemError("pipe", errno);
	}
	if (::pipe(outputPipe) != 0)
	{
		::close(inputPipe[0]);
		::close(inputPipe[1]);
		throw SystemError("pipe", errno);
	}
	try
	{
		setCloseOnExec(inputPipe[0]);
		setCloseOnExec(inputPipe[1]);
		setCloseOnExec(outputPipe[0]);
		setCloseOnExec(outputPipe[1]);
	}
	catch (...)
	{
		::close(inputPipe[0]);
		::close(inputPipe[1]);
		::close(outputPipe[0]);
		::close(outputPipe[1]);
		throw;
	}
	const int	child = ::fork();

	if (child < 0)
	{
		::close(inputPipe[0]);
		::close(inputPipe[1]);
		::close(outputPipe[0]);
		::close(outputPipe[1]);
		throw SystemError("fork", errno);
	}
	if (child == 0)
	{
		// Child: stdin/stdout become the pipes, everything else is closed.
		if (::dup2(inputPipe[0], STDIN_FILENO) < 0
			|| ::dup2(outputPipe[1], STDOUT_FILENO) < 0)
		{
			::_exit(127);
		}
		if (::chdir(Str::parentPath(scriptPath).c_str()) != 0)
		{
			::_exit(127);
		}

		const std::string	script(Str::baseName(scriptPath));
		char *const	argv[3] = {
			const_cast<char *>(interpreter.c_str()),
			const_cast<char *>(script.c_str()),
			NULL
		};
		std::vector<char *>	envp;

		envp.reserve(environment.size() + 1);
		for (std::size_t index = 0; index < environment.size(); ++index)
		{
			envp.push_back(const_cast<char *>(environment[index].c_str()));
		}
		envp.push_back(NULL);
		::execve(interpreter.c_str(), argv, &envp[0]);
		::_exit(127);
	}

	// Parent.
	::close(inputPipe[0]);
	::close(outputPipe[1]);
	_pid = child;
	_input = inputPipe[1];
	_output = outputPipe[0];
	_body = body;
	_offset = 0;
	_reaped = false;
	_inputError = false;
	_outputError = false;
	setNonBlocking(_input);
	setNonBlocking(_output);
}

bool	CgiProcess::running(void) const
{
	return (_pid > 0 && !_reaped);
}

bool	CgiProcess::reaped(void) const
{
	return (_reaped);
}

bool	CgiProcess::inputError(void) const
{
	return (_inputError);
}

bool	CgiProcess::outputError(void) const
{
	return (_outputError);
}

int	CgiProcess::inputFd(void) const
{
	return (_input);
}

int	CgiProcess::outputFd(void) const
{
	return (_output);
}

void	CgiProcess::closeInput(void)
{
	if (_input >= 0)
	{
		::close(_input);
		_input = -1;
	}
}

void	CgiProcess::closeOutput(void)
{
	if (_output >= 0)
	{
		::close(_output);
		_output = -1;
	}
}

bool	CgiProcess::pumpInput(void)
{
	if (_input < 0)
	{
		return (false);
	}
	if (_offset >= _body.size())
	{
		closeInput();
		return (false);
	}
	std::size_t	remaining = _body.size() - _offset;

	if (remaining > WRITE_CHUNK)
	{
		remaining = WRITE_CHUNK;
	}
	const ssize_t	count = ::write(_input, _body.data() + _offset, remaining);

	if (count <= 0)
	{
		// A zero or negative write cannot make progress. No errno inspection:
		// the exchange is failed and the owner tears it down.
		_inputError = true;
		closeInput();
		return (false);
	}
	_offset += static_cast<std::size_t>(count);
	if (_offset >= _body.size())
	{
		closeInput();
		return (false);
	}
	return (true);
}

bool	CgiProcess::readOutput(char *buffer, std::size_t capacity,
	std::size_t &count)
{
	count = 0;
	if (_output < 0)
	{
		return (false);
	}
	if (capacity > READ_CHUNK)
	{
		capacity = READ_CHUNK;
	}
	const ssize_t	got = ::read(_output, buffer, capacity);

	if (got <= 0)
	{
		// 0 is EOF; a negative value is a read failure. Leave the descriptor
		// open so the owner can unregister it from poll before stop() closes
		// it; closing here would leave a stale entry.
		if (got < 0)
		{
			_outputError = true;
		}
		return (false);
	}
	count = static_cast<std::size_t>(got);
	return (true);
}

bool	CgiProcess::reap(int &status)
{
	if (_pid <= 0 || _reaped)
	{
		return (false);
	}
	int	state = 0;
	const pid_t	reaped = ::waitpid(_pid, &state, WNOHANG);

	if (reaped == 0)
	{
		return (false);
	}
	if (reaped < 0)
	{
		_reaped = true;
		_pid = -1;
		return (false);
	}
	_reaped = true;
	_pid = -1;
	status = state;
	return (true);
}

void	CgiProcess::terminate(void)
{
	closeInput();
	closeOutput();
	if (_pid > 0 && !_reaped)
	{
		(void)::kill(_pid, SIGKILL);
		int	state = 0;

		while (::waitpid(_pid, &state, 0) < 0 && errno == EINTR)
		{
		}
		_reaped = true;
	}
	_pid = -1;
}
