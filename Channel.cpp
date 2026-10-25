#include "Channel.hpp"
#include <string>
#include <map>
#include "Client.hpp"

Channel::Channel(const std::string &name) : _name(name), _topic("") {}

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
