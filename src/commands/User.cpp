#include "Server.hpp"
#include "Client.hpp"
#include <sys/socket.h>
#include <iostream>

void	Server::handleUser(Client *client, const std::vector<std::string> &tokens)
{
	if (client->isRegistered())
	{
		std::string err = ":" + _name + " 462 " + (client->getNickname().empty() ? "*" : client->getNickname()) + " :Unauthorized command (already registered)\r\n";
		client->appendToSendBuffer(err);
		return ;
	}
	
	if (tokens.size() < 5)
	{
		std::string err = ":" + _name + " 461 * USER :Not enough parameters\r\n";
		client->appendToSendBuffer(err);
		return ;
	}

	client->setUsername(tokens[1]);

	std::string realname = tokens[4];
	if (!realname.empty() && realname[0] == ':')
		realname = realname.substr(1);
	client->setRealname(realname);

	std::cout << "Client " << client->getFd() << " registered username: " << client->getUsername()
			  << " (realname: " << client->getRealname() << ")" << std::endl;

	checkRegistration(client);
}

void	Server::checkRegistration(Client *client)
{
	bool	passValid = _password.empty() || client->getHasPass();

	if (!client->isRegistered() && client->getNickname() != "*" && !client->getUsername().empty() && passValid)
	{
		client->setRegistered(true);

		std::string welcome = ":" + _name + " 001 " + client->getNickname() + " :Welcome to the FT_IRC Network, " + client->getNickname() + "\r\n";
		welcome += ":" + _name + " 002 " + client->getNickname() + " :Your host is " + _name + ", running version 1.0\r\n";
		welcome += ":" + _name + " 003 " + client->getNickname() + " :This server was created 2026-11-5\r\n";
		welcome += ":" + _name + " 004 " + client->getNickname() + " " + _name + " 1.0 o o\r\n";
		client->appendToSendBuffer(welcome);

		std::cout << "Client " << client->getFd() << " is now fully registered !" << std::endl;
	}
}
