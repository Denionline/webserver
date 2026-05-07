#ifndef SIGNALHANDLER_HPP
# define SIGNALHANDLER_HPP
# include <csignal>

class SignalHandler
{
	private:
		volatile static sig_atomic_t	_running;
										SignalHandler();
										~SignalHandler();

	public:
		static void						handleSignal(const int signal);
		static sig_atomic_t				isRunning();
};

#endif