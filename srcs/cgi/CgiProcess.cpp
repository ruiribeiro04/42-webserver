#include "cgi/CgiProcess.hpp"

#include "http/HttpError.hpp"
#include "network/Socket.hpp"
#include "utils/FileSystem.hpp"

#include <csignal>
#include <cstdlib>

#include <sys/wait.h>
#include <unistd.h>

static const std::size_t READ_SIZE = 64 * 1024;
static const std::size_t MAX_OUTPUT_SIZE = 128 * 1024 * 1024;

static void openPipe(int &readEnd, int &writeEnd)
{
	int ends[2];

	if (pipe(ends) != 0)
		throw HttpError(500);
	readEnd = ends[0];
	writeEnd = ends[1];
	if (!setCloseOnExec(readEnd) || !setCloseOnExec(writeEnd))
		throw HttpError(500);
}

static void closeFd(int &fd)
{
	if (fd != -1)
		close(fd);
	fd = -1;
}

static std::vector<char *> toCharPointers(const std::vector<std::string> &strings)
{
	std::vector<char *> pointers;

	for (std::size_t i = 0; i < strings.size(); ++i)
		pointers.push_back(const_cast<char *>(strings[i].c_str()));
	pointers.push_back(NULL);
	return pointers;
}

CgiProcess::CgiProcess()
	: _pid(-1), _inputFd(-1), _outputFd(-1), _childInputFd(-1), _childOutputFd(-1), _bytesWritten(0)
{
}

CgiProcess::~CgiProcess()
{
	stop();
}

int CgiProcess::inputFd() const
{
	return _inputFd;
}

int CgiProcess::outputFd() const
{
	return _outputFd;
}

const std::string &CgiProcess::output() const
{
	return _output;
}

void CgiProcess::start(const std::string &interpreter, const std::string &scriptPath,
	const std::vector<std::string> &environment)
{
	const std::string directory = directoryOf(scriptPath);
	std::vector<std::string> arguments;

	arguments.push_back(interpreter);
	arguments.push_back(fileNameOf(scriptPath));

	const std::vector<char *> argv = toCharPointers(arguments);
	const std::vector<char *> envp = toCharPointers(environment);

	stop();
	openPipes();
	_pid = fork();
	if (_pid == -1)
		throw HttpError(500);
	if (_pid == 0)
	{
		std::signal(SIGPIPE, SIG_DFL);
		if (connectStandardStreams() && chdir(directory.c_str()) == 0)
			execve(argv[0], &argv[0], &envp[0]);
		std::exit(EXIT_FAILURE);
	}
	closeChildEnds();
}

void CgiProcess::openPipes()
{
	openPipe(_childInputFd, _inputFd);
	openPipe(_outputFd, _childOutputFd);
	if (!setNonBlocking(_inputFd) || !setNonBlocking(_outputFd))
		throw HttpError(500);
}

void CgiProcess::closeChildEnds()
{
	closeFd(_childInputFd);
	closeFd(_childOutputFd);
}

bool CgiProcess::connectStandardStreams() const
{
	return dup2(_childInputFd, STDIN_FILENO) != -1 && dup2(_childOutputFd, STDOUT_FILENO) != -1;
}

void CgiProcess::writeInput(const std::string &body)
{
	const std::size_t remaining = body.size() - _bytesWritten;

	if (remaining > 0)
	{
		const ssize_t count = write(_inputFd, body.data() + _bytesWritten, remaining);

		if (count <= 0)
		{
			closeInput();
			return;
		}
		_bytesWritten += static_cast<std::size_t>(count);
	}
	if (_bytesWritten == body.size())
		closeInput();
}

void CgiProcess::closeInput()
{
	closeFd(_inputFd);
}

bool CgiProcess::readOutput()
{
	char buffer[READ_SIZE];
	const ssize_t count = read(_outputFd, buffer, sizeof(buffer));

	if (count == 0)
		return false;
	if (count < 0)
		throw HttpError(502);

	const std::size_t received = static_cast<std::size_t>(count);

	if (_output.size() + received > MAX_OUTPUT_SIZE)
		throw HttpError(502);
	_output.append(buffer, received);
	return true;
}

void CgiProcess::stop()
{
	closeChildEnds();
	closeFd(_inputFd);
	closeFd(_outputFd);
	if (_pid > 0)
	{
		kill(_pid, SIGKILL);
		waitpid(_pid, NULL, 0);
	}
	_pid = -1;
	_bytesWritten = 0;
	std::string().swap(_output);
}
