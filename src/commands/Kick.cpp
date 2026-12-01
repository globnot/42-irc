#include "Server.hpp"
#include "Channel.hpp"
#include "Client.hpp"

void Server::handleKick(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 3)
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " KICK :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string channelName = tokens[1];
	std::string targetNick = tokens[2];

	std::string reason = client->getNickname();
	if (tokens.size() >= 4)
	{
		reason = tokens[3];
		if (!reason.empty() && reason[0] == ':')
			reason = reason.substr(1);
	}

	std::string lowerChannelName = toLower(channelName);
	std::map<std::string, Channel*>::iterator it = _channels.find(lowerChannelName);
	if (it == _channels.end())
	{
		std::string err = ":" + _name + " 403 " + client->getNickname() + " " + channelName + " :No such channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	Channel *channel = it->second;
	channelName = channel->getName();

	if (!channel->hasMember(client))
	{
		std::string err = ":" + _name + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	if (!channel->isOperator(client))
	{
		std::string err = ":" + _name + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	Client *targetClient = NULL;
	std::string lowerTargetNick = toLower(targetNick);
	const std::map<int, Client*> &members = channel->getMembers();
	for (std::map<int, Client*>::const_iterator mit = members.begin(); mit != members.end(); ++mit)
	{
		if (toLower(mit->second->getNickname()) == lowerTargetNick)
		{
			targetClient = mit->second;
			break;
		}
	}

	if (!targetClient || !channel->hasMember(targetClient))
	{
		std::string err = ":" + _name + " 441 " + client->getNickname() + " " + targetNick + " " + channelName + " :They aren't on that channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}
	std::string realTargetNick = targetClient->getNickname();
	std::string kickMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost KICK " + channelName + " " + realTargetNick + " :" + reason + "\r\n";
	channel->broadcast(kickMsg, NULL);

	channel->removeMember(targetClient->getFd());

	if (channel->getMembers().empty())
	{
		_channels.erase(lowerChannelName);
		delete channel;
	}
}
