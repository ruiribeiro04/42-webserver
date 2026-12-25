#ifndef SOCKET_HPP
#define SOCKET_HPP

#include "config/ServerConfig.hpp"

bool setNonBlocking(int fd);
bool setCloseOnExec(int fd);
int openListeningSocket(const ListenAddress &address);

#endif
