#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"

#include <poll.h>
#include <string>
#include <map>
#include <vector>

#define MAX_CLIENTS 100
class Client;
class Channel;

class Server
{
	private:
		const int _port;
		const std::string _password;
		std::string	_name;
		const int _socket_fd;
		struct pollfd _poll_fds[MAX_CLIENTS];
		int _nfsd;
		/*
		** Tableau de pointeurs vers des objets Client
		** Ce tableau et _poll_fds doivent toujours être syncronisés au même indice pour le même client :
		_poll_fds[2].fd == 5 alors _clients[2]->getFd() == 5
		*/
		Client *_clients[MAX_CLIENTS];
		std::map<std::string, Channel*>	_channels;

		Server(const Server &src);
		Server &operator=(const Server &src);
		void removeClient(int i);

	public:
		Server(int port, const std::string &password);
		~Server();

		void run();

		void	handleCommand(Client *client, const std::string &rawLine);
		void	handlePass(Client *client, const std::vector<std::string> &tokens);
		void	handleNick(Client *client, const std::vector<std::string> &tokens);
		void	handleUser(Client *client, const std::vector<std::string> &tokens);
		void	checkRegistration(Client *client);
		void	handlePing(Client *client, const std::vector<std::string> &tokens);
		void	handleJoin(Client *client, const std::vector<std::string> &tokens);
		Channel*	getChannel(const std::string &name);
		Client*		getClientByNick(const std::string &nick);
};

#endif
