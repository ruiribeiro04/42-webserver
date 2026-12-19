#ifndef WEBSERV_WEBSERV_HPP
# define WEBSERV_WEBSERV_HPP

# include <cstddef>
# include <ctime>
# include <string>
# include <vector>

# include <poll.h>
# include <signal.h>

# include "Buffer.hpp"
# include "Error.hpp"
# include "HttpDate.hpp"
# include "HttpStatus.hpp"
# include "Mime.hpp"
# include "PathResolver.hpp"
# include "PercentCodec.hpp"
# include "PollSet.hpp"
# include "Query.hpp"
# include "Socket.hpp"
# include "Str.hpp"
# include "Uri.hpp"
# include "UriError.hpp"

// Set by the SIGINT/SIGTERM handler; the event loop exits gracefully when it
// becomes non-zero. Defined once, in srcs/main.cpp.
extern volatile sig_atomic_t	g_shutdown;

#endif
