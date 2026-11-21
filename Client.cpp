#include "Client.hpp"
#include <string>

Client::Client(int fd) : _fd(fd), _nickname("*"), _username(""), _is_registered(false), _hasPass(false), _is_quitting(false) {}

Client::~Client(void) {}

int	Client::getFd() const
{
	return (_fd);
}

std::string	Client::getNickname() const
{
	return (_nickname);
}

std::string	Client::getUsername() const
{
	return (_username);
}

std::string	Client::getRealname() const
{
	return (_realname);
}

std::string	Client::getHostname() const
{
	return (_hostname);
}

bool	Client::isRegistered() const
{
	return (_is_registered);
}

bool	Client::getHasPass() const
{
	return (_hasPass);
}

bool	Client::getIsQuitting() const
{
	return (_is_quitting);
}

std::string	&Client::getRecvBuffer()
{
	return (_recvBuffer);
}

std::string	&Client::getSendBuffer()
{
	return (_sendBuffer);
}

void	Client::setNickname(const std::string &nick)
{
	_nickname = nick;
}

void	Client::setUsername(const std::string &user)
{
	_username = user;
}

void	Client::setRealname(const std::string &realname)
{
	_realname = realname;
}

void	Client::setHostname(const std::string &hostname)
{
	_hostname = hostname;
}

void	Client::setRegistered(bool status)
{
	_is_registered = status;
}

void	Client::setHasPass(bool hasPass)
{
	_hasPass = hasPass;
}

void	Client::setIsQuitting(bool is_quitting)
{
	_is_quitting = is_quitting;
}

void	Client::appendToRecvBuffer(const std::string &str)
{
	_recvBuffer += str;
}

void	Client::appendToSendBuffer(const std::string &str)
{
	_sendBuffer += str;
}

void	Client::addInvite(const std::string &channelName)
{
	_invitedChannels.insert(channelName);
}

bool	Client::isInvited(const std::string &channelName) const
{
	return _invitedChannels.find(channelName) != _invitedChannels.end();
}

void	Client::removeInvite(const std::string &channelName)
{
	_invitedChannels.erase(channelName);
}
