#include <SignalHandler.hpp>

SignalHandler::SignalHandler() {}

SignalHandler::~SignalHandler() {}

void SignalHandler::handleSignal(const int signal)
{
	(void)signal;
	SignalHandler::_running = 0;
}

sig_atomic_t SignalHandler::isRunning()
{
	return (SignalHandler::_running);
}
