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
		std::string err = ":" + _name + " 462 * :Unauthorized command (already registered)\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	if (tokens.size() < 2)
	{
		std::string err = ":" + _name + " 461 * PASS :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	std::string	passwordInput = tokens[1];
	if (passwordInput != _password)
	{
		std::string err = ":" + _name + " 464 * :Password incorrect\r\n";
		client->appendToSendBuffer(err);
		return ;
	}
	client->setHasPass(true);
	std::cout << "[Client " << client->getFd() << "] PASS accepted." << std::endl;
	checkRegistration(client);
}
