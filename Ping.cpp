#include "Server.hpp"
#include "Client.hpp"
#include <sys/socket.h>

void	Server::handlePing(Client *client, const std::vector<std::string> &tokens)
{
	std::string	response;
	
	if (tokens.size() > 1)
	{
		response = "PONG " + tokens[1] + "\r\n";
	}
	else
	{
		response = "PONG " + _name + "\r\n";
	}
	send(client->getFd(), response.c_str(), response.length(), 0);
}
