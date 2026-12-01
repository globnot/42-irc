#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <iostream>

void	Server::handleJoin(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2)
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " JOIN :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return ;
    }
	
	std::string channelName = tokens[1];
	if (channelName.empty() || (channelName[0] != '#' && channelName[0] != '&'))
	{
		std::string err = ":" + _name + " 403 " + client->getNickname() + " " + channelName + " :No such channel\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	if (channelName.length() > 50 || channelName.find(' ') != std::string::npos || channelName.find(',') != std::string::npos)
	{
		std::string err = ":" + _name + " 476 " + client->getNickname() + " " + channelName + " :Bad Channel Mask\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	std::string lowerChannelName = toLower(channelName);
	Channel *channel = NULL;
	std::map<std::string, Channel*>::iterator it = _channels.find(lowerChannelName);

	bool isNewChannel = false;
	if (it == _channels.end())
	{
		channel = new Channel(channelName);
		_channels[lowerChannelName] = channel;
		isNewChannel = true;
	}
    else
    {
        channel = it->second;
    }
	
	channelName = channel->getName();
    if (channel->hasMember(client))
	{
        return ;
	}

	if (!isNewChannel)
	{
		if (channel->isInviteOnly() && !client->isInvited(lowerChannelName))
		{
			std::string err = ":" + _name + " 473 " + client->getNickname() + " " + channelName + " :Cannot join channel (+i)\r\n";
			client->appendToSendBuffer(err);
			return ;
		}

		if (channel->hasKey())
		{
			std::string providedKey = (tokens.size() >= 3) ? tokens[2] : "";
			if (providedKey != channel->getKey())
			{
				std::string err = ":" + _name + " 475 " + client->getNickname() + " " + channelName + " :Cannot join channel (+k)\r\n";
				client->appendToSendBuffer(err);
				return ;
			}
		}

		if (channel->hasUserLimit() && channel->getMembers().size() >= channel->getUserLimit())
		{
			std::string err = ":" + _name + " 471 " + client->getNickname() + " " + channelName + " :Cannot join channel (+l)\r\n";
			client->appendToSendBuffer(err);
			return ;
		}
	}

	client->removeInvite(lowerChannelName);
	channel->addMember(client);
	if (isNewChannel)
        channel->addOperator(client);

	std::string joinMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost JOIN " + channelName + "\r\n";
	channel->broadcast(joinMsg, NULL);

	if (channel->getTopic().empty())
	{
		std::string topicMsg = ":" + _name + " 331 " + client->getNickname() + " " + channelName + " :No topic is set\r\n";
		client->appendToSendBuffer(topicMsg);
	}
	else
	{
		std::string topicMsg = ":" + _name + " 332 " + client->getNickname() + " " + channelName + " :" + channel->getTopic() + "\r\n";
		client->appendToSendBuffer(topicMsg);
	}

	std::string namesList = "";
	const std::map<int, Client*> &members = channel->getMembers();
	for (std::map<int, Client*>::const_iterator mit = members.begin(); mit != members.end(); ++mit)
	{
		if (channel->isOperator(mit->second))
			namesList += "@";
		namesList += mit->second->getNickname() + " ";
    }

	std::string rplNames = ":" + _name + " 353 " + client->getNickname() + " = " + channelName + " :" + namesList + "\r\n";
	std::string endNames = ":" + _name + " 366 " + client->getNickname() + " " + channelName + " :End of /NAMES list\r\n";

	client->appendToSendBuffer(rplNames);
	client->appendToSendBuffer(endNames);

	std::cout << "Client " << client->getFd() << " joined channel " << channelName << std::endl;
}
