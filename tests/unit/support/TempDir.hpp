#ifndef WEBSERV_TEST_TEMPDIR_HPP
# define WEBSERV_TEST_TEMPDIR_HPP

# include <cstdlib>
# include <stdexcept>
# include <string>

# include <sys/stat.h>
# include <unistd.h>

// A fresh directory under /tmp for tests that must write real files. The
// contents are left behind on purpose (a failed test should be inspectable);
// mkdtemp makes every run unique, so tests never collide.
class TempDir
{
public:
	TempDir(void) : _path()
	{
		char	pattern[] = "/tmp/webserv-test-XXXXXX";
		const char	*created = ::mkdtemp(pattern);

		if (created == NULL)
		{
			throw std::runtime_error("mkdtemp() failed");
		}
		_path = created;
	}

	const std::string	&path(void) const
	{
		return (_path);
	}

	std::string	child(const std::string &name) const
	{
		return (_path + "/" + name);
	}

	bool	makeDirectory(const std::string &name) const
	{
		return (::mkdir(child(name).c_str(), 0755) == 0);
	}

private:
	TempDir(const TempDir &other);
	TempDir &operator=(const TempDir &other);

	std::string	_path;
};

#endif
