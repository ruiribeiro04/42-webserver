#include "Directory.hpp"

Directory::Directory(void) : _stream(NULL)
{
}

Directory::~Directory(void)
{
	close();
}

bool	Directory::open(const std::string &path)
{
	close();
	_stream = ::opendir(path.c_str());
	return (_stream != NULL);
}

void	Directory::close(void)
{
	if (_stream != NULL)
	{
		::closedir(_stream);
		_stream = NULL;
	}
}

bool	Directory::isOpen(void) const
{
	return (_stream != NULL);
}

bool	Directory::next(std::string &name)
{
	if (_stream == NULL)
	{
		return (false);
	}
	for (;;)
	{
		const struct dirent	*entry = ::readdir(_stream);

		if (entry == NULL)
		{
			return (false);
		}
		name = entry->d_name;
		if (name != "." && name != "..")
		{
			return (true);
		}
	}
}
