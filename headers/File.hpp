#ifndef WEBSERV_FILE_HPP
# define WEBSERV_FILE_HPP

# include <cstddef>
# include <string>

// RAII read-only regular file. It is the only project class that opens disk
// files, so the layering rule stays "filesystem calls live in one place".
//
// openRead() also classifies the failure, because the router needs to map it
// to 403/404 without looking at errno. Symlinks are refused outright
// (decision D-19): the static root is served verbatim, never through a link.
class File
{
public:
	enum OpenResult
	{
		OPENED = 0,
		MISSING,
		DIRECTORY,
		DENIED,
		FAILED
	};

	File(void);
	~File(void);

	OpenResult	openRead(const std::string &path);
	void		close(void);
	bool		isOpen(void) const;
	int			fd(void) const;

	std::size_t	size(void) const;

	// Reads up to capacity bytes. Returns 0 at end of file. Throws
	// SystemError on a read error.
	std::size_t	read(char *buffer, std::size_t capacity);

	void	swap(File &other);

private:
	File(const File &other);
	File &operator=(const File &other);

	int			_fd;
	std::size_t	_size;
};

#endif
