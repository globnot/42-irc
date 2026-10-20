#ifndef SERVER_HPP
#define SERVER_HPP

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

		Server(const Server &src);
		Server &operator=(const Server &src);

	public:
		Server(int port, const std::string &password);
		~Server();

		void run();
};

#endif