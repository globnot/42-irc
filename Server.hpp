#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"

#include <poll.h>
#include <string>

#define MAX_CLIENTS 100

class Server
{
	private:
		const int _port;
		const std::string _password;
		const int _socket_fd;
		struct pollfd _poll_fds[MAX_CLIENTS];
		int _nfsd;
		/*
		** Tableau de pointeurs vers des objets Client
		** Ce tableau et _poll_fds doivent toujours être syncronisés au même indice pour le même client :
		_poll_fds[2].fd == 5 alors _clients[2]->getFd() == 5
		*/
		Client *_clients[MAX_CLIENTS];

		Server(const Server &src);
		Server &operator=(const Server &src);

	public:
		Server(int port, const std::string &password);
		~Server();

		void run();
};

#endif