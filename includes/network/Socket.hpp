#ifndef SOCKET_HPP
#define SOCKET_HPP

#include "config/ServerConfig.hpp"

void setNonBlocking(int fd);
void setCloseOnExec(int fd);
int openListeningSocket(const ListenAddress &address);

#endif
