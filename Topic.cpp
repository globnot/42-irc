#include "Server.hpp"
#include "Channel.hpp"

void Server::handleTopic(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2)
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " TOPIC :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string channelName = tokens[1];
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

	if (tokens.size() == 2)
	{
		std::string currentTopic = channel->getTopic();
		if (currentTopic.empty())
		{
			std::string reply = ":" + _name + " 331 " + client->getNickname() + " " + channelName + " :No topic is set\r\n";
			client->appendToSendBuffer(reply);
		}
		else
		{
			std::string reply = ":" + _name + " 332 " + client->getNickname() + " " + channelName + " :" + currentTopic + "\r\n";
			client->appendToSendBuffer(reply);
		}
		return;
	}

	if (channel->isTopicRestricted() && !channel->isOperator(client))
	{
		std::string err = ":" + _name + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator\r\n";
		client->appendToSendBuffer(err);
		return;
	}

	std::string newTopic = tokens[2];
	if (!newTopic.empty() && newTopic[0] == ':')
		newTopic = newTopic.substr(1);

	channel->setTopic(newTopic);

	std::string topicMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost TOPIC " + channelName + " :" + newTopic + "\r\n";
	channel->broadcast(topicMsg, NULL);
}
