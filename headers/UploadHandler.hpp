#ifndef WEBSERV_UPLOADHANDLER_HPP
# define WEBSERV_UPLOADHANDLER_HPP

# include <string>
# include <vector>

# include "Location.hpp"
# include "Request.hpp"

// Stores POST bodies and removes files for DELETE.
//
// It performs filesystem work only and reports an Outcome; the HTTP status,
// error page and success body stay in StaticHandler. This keeps the mapping
// rules (and the directory traversal defence) in one testable place.
//
// Storage rule: with `upload_store` the bytes land there; without it they land
// at the request path under the location root, which makes POST-then-GET work
// on a plain static tree. Existing files are never overwritten: a second
// upload with the same name is a conflict.
class UploadHandler
{
public:
	enum Outcome
	{
		OK = 0,
		BAD_REQUEST,
		FORBIDDEN,
		NOT_FOUND,
		CONFLICT,
		FAILED
	};

	UploadHandler(void);
	UploadHandler(const UploadHandler &other);
	UploadHandler &operator=(const UploadHandler &other);
	~UploadHandler(void);

	// Saves every uploaded file and appends the stored names to `saved`.
	Outcome	store(const Request &request, const Location &location,
			std::vector<std::string> &saved) const;

	// Deletes the regular file addressed by the request path.
	Outcome	remove(const Request &request, const Location &location) const;

	// Strips directory components and refuses anything that cannot be a
	// single safe file name. Returns false and leaves `clean` untouched.
	static bool	safeFileName(const std::string &raw, std::string &clean);

private:
	Outcome	storeMultipart(const Request &request, const Location &location,
			const std::string &contentType,
			std::vector<std::string> &saved) const;
	Outcome	storeBody(const Request &request, const Location &location,
			std::vector<std::string> &saved) const;
	Outcome	writeFile(const std::string &jail, const std::string &path,
			const std::string &data) const;
	bool	targetFor(const Request &request, const Location &location,
			bool multipart, std::string &directory) const;
};

#endif
