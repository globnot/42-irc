#include "Server.hpp"
#include "Client.hpp"
#include <iostream>
#include <sys/socket.h>

void	Server::handlePass(Client *client, const std::vector<std::string> &tokens)
{
	if (!client)
		return ;

	if (client->getHasPass() || client->isRegistered())
	{
		std::string err = ":server 462 * :Unauthorized command (already registered)\r\n";
		send(client->getFd(), err.c_str(), err.length(), 0);
		return ;
	}

	if (tokens.size() < 2)
	{
		std::string err = ":server 461 * PASS :Not enough parameters\r\n";
		send(client->getFd(), err.c_str(), err.length(), 0);
		return ;
	}

	std::string	passwordInput = tokens[1];
	if (passwordInput != _password)
	{
		std::string err = ":server 464 * :Password incorrect\r\n";
		send(client->getFd(), err.c_str(), err.length(), 0);
		return ;
	}
	client->setHasPass(true);
	std::cout << "[Client " << client->getFd() << "] PASS accepted." << std::endl;
}
