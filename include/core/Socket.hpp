#pragma once

#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

class Socket {
	private:
		/* data */
	public:
		Socket( void );
		Socket( std::string , int );
		~Socket();
};
