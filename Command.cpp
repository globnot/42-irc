#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <vector>
#include <sstream>
#include <sys/socket.h>

static std::vector<std::string>	splitString(const std::string &str)
{
	std::vector<std::string>	tokens;
	std::stringstream	ss(str);
	std::string	token;

	while (ss >> token)
		tokens.push_back(token);
	return (tokens);
}

Client*	Server::getClientByNick(const std::string &nick)
{
	std::map<int, Client*>::iterator it;
	for (it = _clients.begin(); it != _clients.end();)
	{
		if (it->second->getNickname() == nick)
			return (it->second);
		it++;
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
		handlePass(client, tokens);
	else if (command == "NICK")
		handleNick(client, tokens);
	else if (command == "USER")
		handleUser(client, tokens);
	else if (command == "PING")
		handlePing(client, tokens);
	else if (command == "JOIN")
		handleJoin(client, tokens);
	else if (command == "PRIVMSG")
		handlePrivMsg(client, tokens);
}
