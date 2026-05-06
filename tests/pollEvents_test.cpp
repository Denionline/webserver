#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstdlib>
#include <iostream>
#include <unistd.h>
#include <sys/epoll.h>
#include <fcntl.h>

#define MAX_EVENTS 16
#define PORT 9000

bool set_nonblocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags == -1)
		return false;
	return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

int main()
{
	int sockfd = socket(AF_INET, SOCK_STREAM, 0);
	if (sockfd == -1) {
		perror("Failed to create socket");
		return 1;
	}
	if (!set_nonblocking(sockfd))
		return 1;

	sockaddr_in sockaddr;
	sockaddr.sin_family = AF_INET;
	sockaddr.sin_addr.s_addr = INADDR_ANY;
	sockaddr.sin_port = htons(PORT);

	if (bind(sockfd, (struct sockaddr*)&sockaddr, sizeof(sockaddr)) < 0)
	{
		perror("Failed to bind");
		return 1;
	}

	if (listen(sockfd, 10) < 0) {
		perror("Failed to listen");
		return 1;
	}

	int epollFd = epoll_create(MAX_EVENTS);
	struct epoll_event ev, events[MAX_EVENTS];

	ev.events = EPOLLIN;
	ev.data.fd = sockfd;
	epoll_ctl(epollFd, EPOLL_CTL_ADD, sockfd, &ev);

	std::cout << "Server running on port " << PORT << "..." << std::endl;

	while (true)
	{
		int event_count = epoll_wait(epollFd, events, MAX_EVENTS, -1);

		std::cout << "After epoll_wait: " << event_count << std::endl;
		for (int i = 0; i < event_count; i++)
		{
			if (events[i].data.fd == sockfd)
			{
				int client_sock = accept(sockfd, NULL, NULL);
				if (client_sock > 0)
				{
					set_nonblocking(client_sock);

					ev.events = EPOLLIN | EPOLLET;
					ev.data.fd = client_sock;
					epoll_ctl(epollFd, EPOLL_CTL_ADD, client_sock, &ev);

					std::cout << "New client connected: " << client_sock << std::endl;
				}
				else
					break;
			}
			else {
				char buffer[1024] = {0};
				int bytes_read = read(events[i].data.fd, buffer, sizeof(buffer));

				if (bytes_read <= 0)
				{
					std::cout << "Client " << events[i].data.fd << " disconnected." << std::endl;
					close(events[i].data.fd);
				}
				else
				{
					std::cout << "Client " << events[i].data.fd << " says: " << buffer;
					std::string response = "Message received!\n";
					send(events[i].data.fd, response.c_str(), response.size(), 0);
				}
			}
		}
	}

	close(sockfd);
	return 0;
}