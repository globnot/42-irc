#include "Channel.hpp"
#include "Client.hpp"
#include "Server.hpp"

void Server::handleQuit(Client *client, const std::vector<std::string> &tokens)
{
	std::string reason = "Client Quit";

	if (tokens.size() > 1)
	{
		reason = tokens[1];
	}
	std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@localhost QUIT :" + reason + "\r\n";
	std::map<std::string, Channel *>::iterator it;
	for (it = _channels.begin(); it != _channels.end(); it++)
	{
		if (it->second->hasMember(client))
		{
			it->second->broadcast(msg, client);
		}
	}
	/*
	** On ne supprime pas le client ici : run() l'utilise encore juste après handleCommand.
	** On lève le drapeau, et run() fera la suppression.
	*/
	client->setIsQuitting(true);
}
