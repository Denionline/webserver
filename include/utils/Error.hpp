#pragma once

#include <exception>
#include <string>

class	WebserverException : public std::exception
{
protected:
	std::string _msg;
public:
	WebserverException(const std::string& msg) : _msg(msg) {}
	virtual ~WebserverException() throw() {}

	virtual const char* what() const throw()
	{
		return _msg.c_str();
	}
};

class	DefaultException : public WebserverException 
{
public:
	DefaultException(const std::string& msg) : WebserverException("Error: " + msg) {}
};

class	ConfigException : public WebserverException 
{
public:
	ConfigException(const std::string& msg) : WebserverException("Config Error: " + msg) {}
};

class	SocketException : public WebserverException 
{
public:
	SocketException(const std::string& msg) : WebserverException("Socket Error: " + msg) {}
};

class	EpollException : public WebserverException 
{
public:
	EpollException(const std::string& msg) : WebserverException("Epoll Error: " + msg) {}
};