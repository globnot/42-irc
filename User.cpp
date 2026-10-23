#include "Server.hpp"
#include "Client.hpp"
#include <sys/socket.h>
#include <iostream>

void	Server::handleUser(Client *client, const std::vector<std::string> &tokens)
{
	if (client->isRegistered())
	{
		std::string err = ":" + _name + " 462 " + (client->getNickname().empty() ? "*" : client->getNickname()) + " :Unauthorized command (already registered)\r\n";
		send(client->getFd(), err.c_str(), err.length(), 0);
		return ;
	}
	
	if (tokens.size() < 5)
	{
		std::string err = ":" + _name + " 461 * USER :Not enough parameters\r\n";
		send(client->getFd(), err.c_str(), err.length(), 0);
		return ;
	}

	client->setUsername(tokens[1]);
	std::cout << "Client " << client->getFd() << " registered username: " << client->getUsername() << std::endl;

	checkRegistration(client);
}

void	Server::checkRegistration(Client *client)
{
	bool	passValid = _password.empty() || client->getHasPass();

	if (!client->isRegistered() && !client->getNickname().empty() && !client->getUsername().empty() && passValid)
	{
		client->setRegistered(true);

		std::string welcome = ":" + _name + " 001 " + client->getNickname() + " :Welcome to the FT_IRC Network, " + client->getNickname() + "\r\n";
		send(client->getFd(), welcome.c_str(), welcome.length(), 0);

		std::cout << "Client " << client->getFd() << " is now fully registered !" << std::endl;
	}
}
