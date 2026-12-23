#ifndef WEBSERV_WEBSERV_HPP
# define WEBSERV_WEBSERV_HPP

# include <cstddef>
# include <ctime>
# include <string>
# include <vector>

# include <poll.h>
# include <signal.h>

# include "Buffer.hpp"
# include "CgiHandler.hpp"
# include "CgiProcess.hpp"
# include "Client.hpp"
# include "Clock.hpp"
# include "Config.hpp"
# include "ConfigError.hpp"
# include "ConfigLexer.hpp"
# include "ConfigParser.hpp"
# include "Directory.hpp"
# include "Error.hpp"
# include "ErrorPage.hpp"
# include "File.hpp"
# include "Headers.hpp"
# include "Html.hpp"
# include "HttpDate.hpp"
# include "HttpError.hpp"
# include "HttpMethod.hpp"
# include "HttpStatus.hpp"
# include "Listen.hpp"
# include "Listener.hpp"
# include "Location.hpp"
# include "Logger.hpp"
# include "Mime.hpp"
# include "Multipart.hpp"
# include "PathResolver.hpp"
# include "PercentCodec.hpp"
# include "PollSet.hpp"
# include "Query.hpp"
# include "Request.hpp"
# include "RequestParser.hpp"
# include "Response.hpp"
# include "Server.hpp"
# include "ServerConfig.hpp"
# include "Signals.hpp"
# include "Socket.hpp"
# include "StaticHandler.hpp"
# include "Str.hpp"
# include "Token.hpp"
# include "UploadHandler.hpp"
# include "Uri.hpp"
# include "UriError.hpp"
# include "Version.hpp"

// Set by the SIGINT/SIGTERM handler; the event loop exits gracefully when it
// becomes non-zero. Defined once, in srcs/Signals.cpp.
extern volatile sig_atomic_t	g_shutdown;

#endif
