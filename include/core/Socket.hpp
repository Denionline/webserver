#pragma once

#include "iostream"
#include "string"
#include <sys/socket.h>

class Socket {
	private:
		/* data */
	public:
		Socket( void );
		Socket( std::string& , int );
		~Socket();
};
