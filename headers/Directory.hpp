#ifndef WEBSERV_DIRECTORY_HPP
# define WEBSERV_DIRECTORY_HPP

# include <string>

# include <dirent.h>

// RAII directory stream for autoindex. open() reports failure instead of
// throwing, because an unreadable directory is a 403, not a server error.
class Directory
{
public:
	Directory(void);
	~Directory(void);

	bool	open(const std::string &path);
	void	close(void);
	bool	isOpen(void) const;

	// Copies the next entry name into `name`, skipping "." and "..".
	// Returns false at the end of the stream or when not open.
	bool	next(std::string &name);

private:
	Directory(const Directory &other);
	Directory &operator=(const Directory &other);

	DIR	*_stream;
};

#endif
