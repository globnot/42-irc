#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <iostream>

void	Server::handlePrivMsg(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2 || tokens[1].empty())
	{
		std::string err = ":" + _name + " 411 " + client->getNickname() + " :No recipient given (PRIVMSG)\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	if (tokens.size() < 3 || tokens[2].empty())
	{
		std::string err = ":" + _name + " 412 " + client->getNickname() + " :No text to send\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	std::string target = tokens[1];
	std::string message = tokens[2];

	if (target[0] == '#' || target[0] == '&')
	{
		std::string lowerTarget = target;
		for (size_t i = 0; i < lowerTarget.length(); ++i)
		{
			lowerTarget[i] = std::tolower(lowerTarget[i]);
		}
		std::map<std::string, Channel*>::iterator it = _channels.find(lowerTarget);
		if (it == _channels.end())
		{
			std::string err = ":" + _name + " 401 " + client->getNickname() + " " + target + " :No such nick/channel\r\n";
			client->appendToSendBuffer(err);
			return ;
		}

		Channel *channel = it->second;

		if (!channel->hasMember(client))
		{
			std::string err = ":" + _name + " 404 " + client->getNickname() + " " + target + " :Cannot send to channel\r\n";
			client->appendToSendBuffer(err);
			return ;
		}

		std::string fullMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost PRIVMSG " + channel->getName() + " :" + message + "\r\n";
		channel->broadcast(fullMsg, client);
	}
	else
	{
		Client *recipient = getClientByNick(target);
		if (!recipient)
		{
			std::string err = ":" + _name + " 401 " + client->getNickname() + " " + target + " :No such nick/channel\r\n";
			client->appendToSendBuffer(err);
			return ;
	}

		std::string fullMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost PRIVMSG " + recipient->getNickname() + " :" + message + "\r\n";
		recipient->appendToSendBuffer(fullMsg);
	}
}
