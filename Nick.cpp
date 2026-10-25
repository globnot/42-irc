#include "Server.hpp"
#include "Client.hpp"
#include <iostream>
#include <sys/socket.h>

void	Server::handleNick(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2 || tokens[1].empty())
	{
		std::string err = ":" + _name + " 431 * :No nickname given\r\n";
		client->appendToSendBuffer(err);
		return ;
	}
	std::string	newNick = tokens[1];
	for (int i = 0; i < MAX_CLIENTS; ++i)
	{
		if (_clients[i] != NULL && _clients[i]->getNickname() == newNick)
		{
			std::string err = ":" + _name + " 433 * " + newNick + " :Nickname is already in use\r\n";
			client->appendToSendBuffer(err);
			return;
		}
	}
	client->setNickname(newNick);
	std::cout << "Client " << client->getFd() << " registered nickname: " << newNick << std::endl;
}
