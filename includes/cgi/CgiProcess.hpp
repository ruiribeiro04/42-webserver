#ifndef CGIPROCESS_HPP
#define CGIPROCESS_HPP

#include <cstddef>
#include <string>
#include <vector>

#include <sys/types.h>

class CgiProcess
{
public:
	CgiProcess();
	~CgiProcess();

	void start(const std::string &interpreter, const std::string &scriptPath,
		const std::vector<std::string> &environment);
	void stop();

	int inputFd() const;
	int outputFd() const;

	void writeInput(const std::string &body);
	void closeInput();

	bool readOutput();
	const std::string &output() const;

private:
	CgiProcess(const CgiProcess &other);
	CgiProcess &operator=(const CgiProcess &other);

	void openPipes();
	void closeChildEnds();
	bool connectStandardStreams() const;

	pid_t _pid;
	int _inputFd;
	int _outputFd;
	int _childInputFd;
	int _childOutputFd;
	std::size_t _bytesWritten;
	std::string _output;
};

#endif
