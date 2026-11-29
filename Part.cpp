#include "Channel.hpp"
#include "Client.hpp"
#include "Server.hpp"
#include <cstddef>

void Server::handlePart(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2)
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " PART :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string channelName = tokens[1];
	std::map<std::string, Channel *>::iterator it = _channels.find(toLower(channelName));
	if (it == _channels.end())
	{
		std::string err = ":" + _name + " 403 " + client->getNickname() + " " + channelName + " :No such channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}
	Channel *channel = it->second;
	if (!channel->hasMember(client))
	{
		std::string err = ":" + _name + " 442 " + client->getNickname() + " " + channel->getName() + " :You're not on that channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string reason = "Client Part";

	if (tokens.size() > 2)
	{
		reason = tokens[2];
	}
	std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost PART " + channel->getName() + " :" + reason + "\r\n";
	/*
	** On diffuse AVANT de retirer le client, à tous les membres (NULL = personne d'exclu) :
		celui qui part doit recevoir sa propre confirmation.
	** Puis on le retire, et on supprime le channel s'il est vide.
	*/
	channel->broadcast(msg, NULL);
	channel->removeMember(client->getFd());
	if (channel->getMemberCount() == 0)
	{
		delete channel;
		_channels.erase(it);
	}
}
