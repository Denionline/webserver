#include "Socket.hpp"

int	main( int argc , char *argv[] ) {
	(--argc, ++argv);

	Socket	socket("127.0.0.1", 9000);
}