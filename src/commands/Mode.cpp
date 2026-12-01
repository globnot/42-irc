#include "Server.hpp"
#include "Channel.hpp"
#include "Client.hpp"
#include <cstdlib>
#include <sstream>

static std::string sizeToString(size_t val)
{
	std::ostringstream oss;
	oss << val;
	return (oss.str());
}

void Server::handleMode(Client *client, const std::vector<std::string> &tokens)
{
	if (tokens.size() < 2 || tokens[1].empty())
	{
		std::string err = ":" + _name + " 461 " + client->getNickname() + " MODE :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	std::string target = tokens[1];
	if (target[0] != '#' && target[0] != '&')
		return ;

	std::string lowerChannelName = toLower(target);
	std::map<std::string, Channel*>::iterator it = _channels.find(lowerChannelName);
	if (it == _channels.end())
	{
		std::string err = ":" + _name + " 403 " + client->getNickname() + " " + target + " :No such channel\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	Channel *channel = it->second;
	std::string channelName = channel->getName();

	if (!channel->hasMember(client))
	{
		std::string err = ":" + _name + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	if (tokens.size() == 2)
	{
		std::string modes = "+";
		std::string modeParams = "";
		if (channel->isInviteOnly())
			modes += "i";
		if (channel->isTopicRestricted())
			modes += "t";
		if (channel->hasKey())
		{
			modes += "k";
			modeParams += " " + channel->getKey();
		}
		if (channel->hasUserLimit())
		{
			modes += "l";
			modeParams += " " + sizeToString(channel->getUserLimit());
		}
		if (modes == "+")
			modes = "";

		std::string rpl = ":" + _name + " 324 " + client->getNickname() + " " + channelName + " :" + modes + modeParams + "\r\n";
		client->appendToSendBuffer(rpl);
		return ;
	}

	if (!channel->isOperator(client))
	{
		std::string err = ":" + _name + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	std::string modeString = tokens[2];
	size_t argIndex = 3;
	bool adding = true;
	char lastSign = 0;

	std::string appliedModes = "";
	std::string appliedParams = "";

	for (size_t i = 0; i < modeString.size(); ++i)
	{
		char c = modeString[i];
		if (c == '+')
		{
			adding = true;
			continue ;
		}
		if (c == '-')
		{
			adding = false;
			continue ;
		}

		char neededSign = adding ? '+' : '-';

		if (c == 'i')
		{
			if (channel->isInviteOnly() != adding)
			{
				channel->setInviteOnly(adding);
				if (lastSign != neededSign)
				{
					appliedModes += neededSign;
					lastSign = neededSign;
				}
				appliedModes += 'i';
			}
		}
		else if (c == 't')
		{
			if (channel->isTopicRestricted() != adding)
			{
				channel->setTopicRestricted(adding);
				if (lastSign != neededSign)
				{
					appliedModes += neededSign;
					lastSign = neededSign;
				}
				appliedModes += 't';
			}
		}
		else if (c == 'k')
		{
			if (adding)
			{
				if (argIndex >= tokens.size() || tokens[argIndex].empty())
				{
					std::string err = ":" + _name + " 461 " + client->getNickname() + " MODE :Not enough parameters\r\n";
					client->appendToSendBuffer(err);
					return ;
				}
				std::string key = tokens[argIndex++];
				channel->setKey(key);
				if (lastSign != '+')
				{
					appliedModes += '+';
					lastSign = '+';
				}
				appliedModes += 'k';
				appliedParams += " " + key;
			}
			else
			{
				if (channel->hasKey())
				{
					channel->clearKey();
					if (lastSign != '-')
					{
						appliedModes += '-';
						lastSign = '-';
					}
					appliedModes += 'k';
				}
			}
		}
		else if (c == 'o')
		{
			if (argIndex >= tokens.size() || tokens[argIndex].empty())
			{
				std::string err = ":" + _name + " 461 " + client->getNickname() + " MODE :Not enough parameters\r\n";
				client->appendToSendBuffer(err);
				return ;
			}
			std::string targetNick = tokens[argIndex++];
			Client *targetClient = NULL;
			std::string lowerNick = toLower(targetNick);
			const std::map<int, Client*> &members = channel->getMembers();
			for (std::map<int, Client*>::const_iterator mit = members.begin(); mit != members.end(); ++mit)
			{
				if (toLower(mit->second->getNickname()) == lowerNick)
				{
					targetClient = mit->second;
					break ;
				}
			}
			if (!targetClient)
			{
				std::string err = ":" + _name + " 441 " + client->getNickname() + " " + targetNick + " " + channelName + " :They aren't on that channel\r\n";
				client->appendToSendBuffer(err);
				return ;
			}
			if (adding)
			{
				if (!channel->isOperator(targetClient))
				{
					channel->addOperator(targetClient);
					if (lastSign != '+')
					{
						appliedModes += '+';
						lastSign = '+';
					}
					appliedModes += 'o';
					appliedParams += " " + targetClient->getNickname();
				}
			}
			else
			{
				if (channel->isOperator(targetClient))
				{
					channel->removeOperator(targetClient->getFd());
					if (lastSign != '-')
					{
						appliedModes += '-';
						lastSign = '-';
					}
					appliedModes += 'o';
					appliedParams += " " + targetClient->getNickname();
				}
			}
		}
		else if (c == 'l')
		{
			if (adding)
			{
				if (argIndex >= tokens.size() || tokens[argIndex].empty())
				{
					std::string err = ":" + _name + " 461 " + client->getNickname() + " MODE :Not enough parameters\r\n";
					client->appendToSendBuffer(err);
					return ;
				}
				std::string limitStr = tokens[argIndex++];
				long val = std::strtol(limitStr.c_str(), NULL, 10);
				if (val > 0)
				{
					size_t limit = static_cast<size_t>(val);
					channel->setUserLimit(limit);
					if (lastSign != '+')
					{
						appliedModes += '+';
						lastSign = '+';
					}
					appliedModes += 'l';
					appliedParams += " " + sizeToString(limit);
				}
			}
			else
			{
				if (channel->hasUserLimit())
				{
					channel->clearUserLimit();
					if (lastSign != '-')
					{
						appliedModes += '-';
						lastSign = '-';
					}
					appliedModes += 'l';
				}
			}
		}
		else if (c == 'b')
		{
			continue;
		}
		else
		{
			std::string err = ":" + _name + " 472 " + client->getNickname() + " " + c + " :is unknown mode char to me\r\n";
			client->appendToSendBuffer(err);
			return ;
		}
	}

	if (!appliedModes.empty())
	{
		std::string hostname = client->getHostname().empty() ? "localhost" : client->getHostname();
		std::string modeMsg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + hostname
			+ " MODE " + channelName + " :" + appliedModes + appliedParams + "\r\n";
		channel->broadcast(modeMsg, NULL);
	}
}
