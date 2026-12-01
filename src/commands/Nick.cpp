#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <iostream>
#include <sys/socket.h>

bool	isValidNickname(const std::string &nick)
{
	if (nick.empty())
		return false;

	if (nick[0] == '#' || nick[0] == '&' || nick[0] == ':' || nick[0] == '$' || std::isdigit(nick[0]))
        return false;

	std::string forbidden = " ,*?!@#$:.";
	for (size_t i = 0; i < nick.length(); ++i)
	{
		if (forbidden.find(nick[i]) != std::string::npos)
			return false;
	}
	return true;
}

void	Server::handleNick(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2 || tokens[1].empty())
	{
		std::string err = ":" + _name + " 431 * :No nickname given\r\n";
		client->appendToSendBuffer(err);
		return ;
	}
	std::string	newNick = tokens[1];
	if (!isValidNickname(newNick))
	{
		std::string nick = client->getNickname().empty() ? "*" : client->getNickname();
		std::string err = ":" + _name + " 432 " + nick + " " + newNick + " :Erroneous nickname\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	Client *existingClient = getClientByNick(newNick);
    if (existingClient && existingClient != client)
    {
        std::string err = ":" + _name + " 433 * " + newNick + " :Nickname is already in use\r\n";
        client->appendToSendBuffer(err);
        return;
    }

	std::string oldNick = client->getNickname();
	client->setNickname(newNick);
	std::cout << "Client " << client->getFd() << " registered nickname: " << newNick << std::endl;
    if (!oldNick.empty() && oldNick != "*" && oldNick != newNick)
    {
        std::string prefix = oldNick + "!" + client->getUsername() + "@" + client->getHostname();
        std::string nickMessage = ":" + prefix + " NICK :" + newNick + "\r\n";
        client->appendToSendBuffer(nickMessage);

		std::vector<Channel*> channels = getChannelsForClient(client);
        for (size_t i = 0; i < channels.size(); ++i)
        {
            channels[i]->broadcast(nickMessage, client);
        }
    }

	checkRegistration(client);
}
