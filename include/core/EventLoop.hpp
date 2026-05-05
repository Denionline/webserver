#pragma once

#include "Server.hpp"
#include "Error.hpp"

#include <vector>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sstream>

#define MAX_EVENTS 16

void		EventLoop(Server server);