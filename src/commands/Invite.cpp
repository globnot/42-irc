#include "Server.hpp"
#include "Channel.hpp"
#include "Client.hpp"

void Server::handleInvite(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 3 || tokens[1].empty() || tokens[2].empty())
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " INVITE :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string targetNick = tokens[1];
	std::string channelName = tokens[2];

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
	for (std::map<int, Client*>::const_iterator cit = _clients.begin(); cit != _clients.end(); ++cit)
	{
		if (toLower(cit->second->getNickname()) == lowerTargetNick)
		{
			targetClient = cit->second;
			break;
		}
	}

	if (!targetClient)
	{
		std::string err = ":" + _name + " 401 " + client->getNickname() + " " + targetNick + " :No such nick/channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	if (channel->hasMember(targetClient))
	{
		std::string err = ":" + _name + " 443 " + client->getNickname() + " " + targetClient->getNickname() + " " + channelName + " :is already on channel\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	targetClient->addInvite(toLower(channelName));

	std::string rpl = ":" + _name + " 341 " + client->getNickname() + " " + targetClient->getNickname() + " " + channelName + "\r\n";
	client->appendToSendBuffer(rpl);

	std::string hostname = client->getHostname().empty() ? "localhost" : client->getHostname();
	std::string inviteMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + hostname + " INVITE " + targetClient->getNickname() + " :" + channelName + "\r\n";
	targetClient->appendToSendBuffer(inviteMsg);
}
