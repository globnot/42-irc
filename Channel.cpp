#include "Channel.hpp"
#include <string>
#include <map>
#include "Client.hpp"

Channel::Channel(const std::string &name) : _name(name), _topic(""),
	_inviteOnly(false), _topicRestricted(false), _key(""),
	_hasKey(false), _userLimit(0), _hasUserLimit(false) {}

Channel::~Channel()
{
	_members.clear();
	_operators.clear();
}

std::string	Channel::getName() const
{
	return (_name);
}

std::string	Channel::getTopic() const
{
	return (_topic);
}

void	Channel::setTopic(const std::string &topic)
{
	_topic = topic;
}

bool Channel::isInviteOnly() const
{
	return _inviteOnly;
}

void Channel::setInviteOnly(bool inviteOnly)
{
	_inviteOnly = inviteOnly;
}

bool Channel::isTopicRestricted() const
{
	return _topicRestricted;
}

void Channel::setTopicRestricted(bool topicRestricted)
{
	_topicRestricted = topicRestricted;
}

bool Channel::hasKey() const
{
	return _hasKey;
}

std::string Channel::getKey() const
{
	return _key;
}

void Channel::setKey(const std::string &key)
{
	_key = key;
	_hasKey = true;
}

void Channel::clearKey()
{
	_key.clear();
	_hasKey = false;
}

bool Channel::hasUserLimit() const
{
	return _hasUserLimit;
}

size_t Channel::getUserLimit() const
{
	return _userLimit;
}

void Channel::setUserLimit(size_t limit)
{
	_userLimit = limit;
	_hasUserLimit = true;
}

void Channel::clearUserLimit()
{
	_userLimit = 0;
	_hasUserLimit = false;
}

void	Channel::addMember(Client *client)
{
	if (client)
	{
		_members[client->getFd()] = client;
    }
}

void	Channel::removeMember(int fd)
{
	_members.erase(fd);
	_operators.erase(fd);
}

bool	Channel::hasMember(Client *client) const
{
	if (!client) 
		return (false);
	return (_members.find(client->getFd()) != _members.end());
}

void	Channel::addOperator(Client *client)
{
	if (client && hasMember(client))
	{
		_operators[client->getFd()] = client;
	}
}

void	Channel::removeOperator(int fd)
{
	_operators.erase(fd);
}

bool	Channel::isOperator(Client *client) const
{
	if (!client)
		return (false);
	return (_operators.find(client->getFd()) != _operators.end());
}

const std::map<int, Client*> &Channel::getMembers() const
{
	return (_members);
}

void	Channel::broadcast(const std::string &message, Client *sender)
{
	for (std::map<int, Client*>::iterator it = _members.begin(); it != _members.end(); ++it)
	{
		if (sender && it->second == sender)
		{
			continue;
		}
		it->second->appendToSendBuffer(message);
	}
}

size_t	Channel::getMemberCount() const
{
	return (_members.size());
}
