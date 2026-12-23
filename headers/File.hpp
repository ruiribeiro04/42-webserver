#ifndef WEBSERV_FILE_HPP
# define WEBSERV_FILE_HPP

# include <cstddef>
# include <ctime>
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
		EXISTS,
		FAILED
	};

	File(void);
	~File(void);

	OpenResult	openRead(const std::string &path);
	void		close(void);
	bool		isOpen(void) const;
	int			fd(void) const;

	std::size_t	size(void) const;
	time_t		modified(void) const;

	// Reads up to capacity bytes. Returns 0 at end of file. Throws
	// SystemError on a read error.
	std::size_t	read(char *buffer, std::size_t capacity);

	// Creates a new regular file without following symlinks; never
	// overwrites an existing path (EXISTS). Missing parent -> MISSING.
	OpenResult	create(const std::string &path);

	// Writes the whole buffer, throwing SystemError on failure.
	void		write(const char *data, std::size_t length);
	void		write(const std::string &data);

	// Deletes a regular file without following symlinks. Directories and
	// symlinks are refused, so a route can never erase outside its root.
	static bool	erase(const std::string &path);

	// True when `path` is `root` or lexically below it, and every directory
	// between the two is a real directory (not a symlink). `root` itself is
	// trusted configuration. The final component is checked by openRead(),
	// create() and erase(). A missing intermediate component is not a symlink
	// escape, so it is accepted and reported as MISSING by the caller.
	static bool	isContained(const std::string &root, const std::string &path);

	void	swap(File &other);

private:
	File(const File &other);
	File &operator=(const File &other);

	int			_fd;
	std::size_t	_size;
	time_t		_modified;
};

#endif
