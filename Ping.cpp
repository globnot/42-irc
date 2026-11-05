#include "Server.hpp"
#include "Client.hpp"
#include <sys/socket.h>

void	Server::handlePing(Client *client, const std::vector<std::string> &tokens)
{
	std::string	response;
	
	if (tokens.size() > 1)
	{
		response = ":" + _name + " PONG " + _name + " " + tokens[1] + "\r\n";
	}
	else
	{
		response = ":" + _name + " PONG " + _name + " :" + _name + "\r\n";
	}
	client->appendToSendBuffer(response);
}
