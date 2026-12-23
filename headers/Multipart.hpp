#ifndef WEBSERV_MULTIPART_HPP
# define WEBSERV_MULTIPART_HPP

# include <cstddef>
# include <string>
# include <vector>

// multipart/form-data request bodies, as sent by browser file inputs.
//
// Only the parts that carry a filename are kept: text fields have no meaning
// for an upload endpoint and are skipped, which also bounds memory to the body
// already accepted by the parser. Malformed framing throws HttpError(400); the
// server never guesses where a part ends.
class Multipart
{
public:
	struct Part
	{
		std::string	disposition;
		std::string	filename;
		std::string	contentType;
		std::string	data;

		Part(void) : disposition(), filename(), contentType(), data()
		{
		}
	};

	typedef std::vector<Part>	Parts;

	static const std::size_t	MAX_PARTS;
	static const std::size_t	MAX_PART_HEADER;

	// True for any case/spacing of "multipart/form-data; boundary=...".
	static bool	isMultipart(const std::string &contentType);

	// Extracts the boundary parameter. Throws HttpError(400) when it is
	// missing, empty or longer than the RFC limit.
	static std::string	boundary(const std::string &contentType);

	// Splits the body and keeps the file parts. Throws HttpError(400) on
	// malformed framing or too many parts.
	static void	parse(const std::string &body, const std::string &boundary,
			Parts &parts);

	// Extracts filename="..." from a Content-Disposition value.
	static bool	filenameOf(const std::string &disposition,
			std::string &filename);

private:
	Multipart(void);
	Multipart(const Multipart &other);
	Multipart &operator=(const Multipart &other);
};

#endif
