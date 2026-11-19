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
    ** Vrai apres un QUIT : ce client doit etre retiré par run() des que ses commandes sont traitees.
    ** C'est un signal (un drapeau) entre handleQuit (qui décide) et run() (qui éxecute et qui supprime).
    ** handleQuit ne peut pas supprimer lui meme car run() utilise encore ce lient juste apres.
    */
	client->setIsQuitting(true);
}
