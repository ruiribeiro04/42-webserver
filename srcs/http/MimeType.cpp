#include "http/MimeType.hpp"

#include "utils/FileSystem.hpp"

struct MimeEntry
{
	const char *extension;
	const char *type;
};

static const MimeEntry MIME_TYPES[] = {{".html", "text/html"}, {".htm", "text/html"},
	{".css", "text/css"}, {".js", "text/javascript"}, {".json", "application/json"},
	{".txt", "text/plain"}, {".md", "text/markdown"}, {".xml", "application/xml"},
	{".svg", "image/svg+xml"}, {".png", "image/png"}, {".jpg", "image/jpeg"},
	{".jpeg", "image/jpeg"}, {".gif", "image/gif"}, {".webp", "image/webp"},
	{".ico", "image/x-icon"}, {".pdf", "application/pdf"}, {".zip", "application/zip"},
	{".gz", "application/gzip"}, {".mp4", "video/mp4"}, {".webm", "video/webm"},
	{".mp3", "audio/mpeg"}, {".wav", "audio/wav"}, {".woff", "font/woff"}, {".woff2", "font/woff2"},
	{".ttf", "font/ttf"}};

std::string mimeType(const std::string &path)
{
	const std::string extension = extensionOf(path);
	const std::size_t count = sizeof(MIME_TYPES) / sizeof(MIME_TYPES[0]);

	for (std::size_t i = 0; i < count; ++i)
		if (extension == MIME_TYPES[i].extension)
			return MIME_TYPES[i].type;
	return "application/octet-stream";
}
