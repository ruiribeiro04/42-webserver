#ifndef WEBSERV_CGIPROCESS_HPP
# define WEBSERV_CGIPROCESS_HPP

# include <cstddef>
# include <string>
# include <vector>

// One CGI child process. It owns both pipes and the pid, and its destructor
// kills and reaps the child: a slot can never leak a process or a descriptor.
//
// The parent sides of the pipes are non-blocking; the event loop drives them
// only after poll() reports readiness, and nothing here inspects errno for
// control flow after an I/O call.
class CgiProcess
{
public:
	CgiProcess(void);
	~CgiProcess(void);

	// Forks, redirects the pipes and execs the interpreter in the script's
	// directory. Throws SystemError when pipe/fork fails.
	void	start(const std::string &interpreter,
			const std::string &scriptPath,
			const std::vector<std::string> &environment,
			const std::string &body);

	bool	running(void) const;
	bool	reaped(void) const;

	// True after a pipe write (input) or read (output) failed. EOF is not an
	// error: only a negative return value sets these flags.
	bool	inputError(void) const;
	bool	outputError(void) const;

	int		inputFd(void) const;
	int		outputFd(void) const;

	// Writes the next slice of the request body. Closes the input pipe at the
	// end. A write failure also closes it (the child may not read stdin).
	// Returns true while the input pipe remains open.
	bool	pumpInput(void);

	// Reads once from stdout. Returns false at EOF or on error; `count` is
	// the number of bytes placed in the buffer.
	bool	readOutput(char *buffer, std::size_t capacity,
			std::size_t &count);

	// Reaps a child that already exited. Returns true when it was reaped and
	// stores its wait status. Never blocks.
	bool	reap(int &status);

	// SIGKILLs a running child and waits for it. Idempotent.
	void	terminate(void);

private:
	CgiProcess(const CgiProcess &other);
	CgiProcess &operator=(const CgiProcess &other);

	void	closeInput(void);
	void	closeOutput(void);

	int			_pid;
	int			_input;
	int			_output;
	std::string	_body;
	std::size_t	_offset;
	bool		_reaped;
	bool		_inputError;
	bool		_outputError;
};

#endif
