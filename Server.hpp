#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"

#include <poll.h>
#include <string>
#include <map>
#include <vector>

#define MAX_CLIENTS 100
#define BUFFER_LIMIT 512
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
		** Les clients connectes, rangés par leur fd : _clients[5] est le Client dont le fd vaut 5.
		** Contrairement a _poll_fds, il n'y a pas d'ordre ni d'indice a syncroniser :
		pour retrouver le client du slot i de _poll_fds, on cherche la clé _poll_fds[i].fd.
		*/
		std::map<int, Client*> _clients;
		std::map<std::string, Channel*>	_channels;

		Server(const Server &src);
		Server &operator=(const Server &src);
		void removeClient(int i);
		Client* getClient(int fd);
		std::vector<Channel*> getChannelsForClient(Client *client);
		std::string toLower(const std::string &str) const;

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
		void	handlePrivMsg(Client *client, const std::vector<std::string> &tokens);
		void	handleTopic(Client *client, const std::vector<std::string> &tokens);
		void	handleKick(Client *client, const std::vector<std::string> &tokens);
		void	handleQuit(Client *client, const std::vector<std::string> &tokens);
		void	handleInvite(Client *client, const std::vector<std::string> &tokens);
		void	handleMode(Client *client, const std::vector<std::string> &tokens);
		Channel*	getChannel(const std::string &name);
		Client*		getClientByNick(const std::string &nick);
};

#endif
