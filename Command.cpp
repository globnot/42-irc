#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <vector>
#include <sstream>
#include <sys/socket.h>

static std::vector<std::string>	splitString(const std::string &str)
{
	std::vector<std::string>	tokens;
	std::string	current = "";
	bool	in_trailing = false;

	for (size_t i = 0; i < str.length(); ++i)
	{
		char c = str[i];

		if (c == '\r' || c == '\n')
			continue;

		if (c == ' ' && !in_trailing)
		{
			if (!current.empty())
			{
				tokens.push_back(current);
				current.clear();
			}
		}
		else if (c == ':' && current.empty() && !in_trailing)
		{
			in_trailing = true;
		}
		else
		{
			current += c;
		}
	}
	if (!current.empty())
	{
		tokens.push_back(current);
	}
	return (tokens);
}

Client*	Server::getClientByNick(const std::string &nick)
{
	std::map<int, Client*>::iterator it;
	std::string lowerNick = toLower(nick);

	for (it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (toLower(it->second->getNickname()) == lowerNick)
			return (it->second);
	}
	return NULL;
}

Channel* Server::getChannel(const std::string &name)
{
	std::map<std::string, Channel*>::iterator it = _channels.find(name);
	if (it != _channels.end())
		return it->second;
	return NULL;
}

std::string Server::toLower(const std::string &str) const
{
	std::string lowerStr = str;
	for (size_t i = 0; i < lowerStr.length(); ++i)
	{
		lowerStr[i] = std::tolower(static_cast<unsigned char>(lowerStr[i]));
	}
	return (lowerStr);
}

void	Server::handleCommand(Client *client, const std::string &rawLine)
{
	std::vector<std::string>	tokens = splitString(rawLine);
	if (tokens.empty())
		return ;

	std::string	command = tokens[0];
	for (size_t i = 0; i < command.length(); ++i)
		command[i] = std::toupper(command[i]);

	if (command == "CAP")
	{
		std::string	response = ":" + _name + " CAP * LS :\r\n";
		client->appendToSendBuffer(response);
		return;
	}
	else if (command == "PASS")
	{
		handlePass(client, tokens);
		return;
	}
	else if (command == "QUIT")
	{
		handleQuit(client, tokens);
		return;
	}
	if (!client->getHasPass())
	{
		std::string err = ":" + _name + " 451 * :You have not registered\r\n";
		client->appendToSendBuffer(err);
		return;
	}
	else if (command == "PING")
	{
		handlePing(client, tokens);
		return;
	}
	else if (command == "NICK")
	{
		handleNick(client, tokens);
		return;
	}
	else if (command == "USER")
	{
		handleUser(client, tokens);
		return;
	}
	if (!client->isRegistered())
	{
		std::string nick = client->getNickname().empty() ? "*" : client->getNickname();
		std::string err = ":" + _name + " 451 " + nick + " :You have not registered\r\n";
		client->appendToSendBuffer(err);
		return;
	}
	if (command == "JOIN")
		handleJoin(client, tokens);
	else if (command == "PRIVMSG")
		handlePrivMsg(client, tokens);
	else if (command == "TOPIC")
		handleTopic(client, tokens);
	else if (command == "KICK")
		handleKick(client, tokens);
	else if (command == "INVITE")
		handleInvite(client, tokens);
	else if (command == "MODE")
		handleMode(client, tokens);
	else if (command == "PART")
		handlePart(client, tokens);
	else if (command == "WHO" || command == "WHOIS")
		return;
	else
	{
		std::string err = ":" + _name + " 421 " + client->getNickname() + " " + command + " :Unknown command\r\n";
		client->appendToSendBuffer(err);
	}
}
