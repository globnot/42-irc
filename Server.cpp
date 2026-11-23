#include "Server.hpp"
#include "Channel.hpp"
#include "Client.hpp"

#include <cstdio>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <csignal>
#include <arpa/inet.h>

/*
** sig_atomic_t= un type d'entier prevu pour les signaux. Garanti que l'ecriture se fait d'un seul coup.
** volatile = dit au compilo : cette variable peut changer sans que mon code l'ait modifié, donc relis la a chaque fois.
*/
volatile sig_atomic_t g_sigInt = 0;

static void handlerSigInt(int signum)
{
	(void) signum;
	g_sigInt = 1;
}

Server::Server(int port, const std::string &password) :
	_port(port),
	_password(password),
	_name("ft_irc"),
	/*
	** Creer un socket TCP (une prise (relie a rien pour l'instant) capable d'envoyer/recevoir des donnees).
	** AF_INET : on veut une adresse IPv4.
	** SOCK_STREAM : on veut une connextion en mode flux fiable et ordonne (TCP).
	** 0 : laisse le systeme choisir automatiquement le protocole par defaut (TCP ici).
	** Retour : un fd representant le socket.
	*/
	_socket_fd(socket(AF_INET, SOCK_STREAM, 0)),
	_nfsd(0)
{
	if (_socket_fd == -1)
	{
		perror("socket");
		/*
		** std::runtime_error est une classe de la lib standard faite pour reprensenter une erreur lors de l'execution du programme.
		On l'utilise ici car on n'a pas notre propre classe d'exception custom.
		** Elle transorte un message (jusqu'au try catch du main).
		** C'est "throw" qui déclanche cela.
		** Consequence : arret du programme.
		*/
		throw std::runtime_error("socket creation failed");
	}

	/*
	** Par defaut le socket est bloquant: si on appelle recv() et qu'il n'y a rien a lire, le programme se met en 
	pause et attend. Avec 50 clients, un seul client silencieux pourrait bloquer le serveur.
	** Donc on applique cette methode pour le rendre non-bloquant.
	*/
	int socket_nonblock = fcntl(_socket_fd, F_SETFL, O_NONBLOCK);
	if (socket_nonblock == -1)
	{
		perror("fcntl");
		close(_socket_fd);
		throw std::runtime_error("socket nonblock failed");
	}

	/*
	** setsockopt() : modifie une option du socket, ici SO_REUSEADDR (niveau SOL_SOCKET = l'option
	concerne le socket lui-meme).
	** Probleme : quand on arrete le serveur alors qu'un client etait connecte, le systeme garde le
	port "reserve" environ une minute (etat TIME_WAIT). Un bind() immediat echoue alors avec
	"Address already in use".
	** SO_REUSEADDR autorise a reutiliser le port meme dans cet etat : on peut relancer le serveur tout
	de suite.
	** reuse = 1 : la valeur de l'option (1 = active). setsockopt attend un pointeur vers cette valeur
	(&reuse) et sa taille (sizeof(reuse)).
	*/
	int reuse = 1;
	int socket_reuse = setsockopt(_socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
	if (socket_reuse == -1)
	{
		perror("setsockopt");
		close(_socket_fd);
		throw std::runtime_error("setsockopt failed");
	}

	/*
	** Remplir un sockaddr_in (la fiche d'adresse, je veux le numero "port" sur toutes les interfaces reseaux de la machine).
	** Interface reseau : wifi ou ethernet par exemple.
	** sin_family : doit correspondre a la famille du socket.
	** sin_port : le port sur lequel ecouter. Il passe par htons() (host to network short) pour que toutes les machines
	se comprennent quel que soit leur processeur (qui range les entiers dans un ordre qui leur est propre)
	** sin_addr.s_addr : l'adresse IP sur laquelle ecouter. INADDR_ANY signifie "toutes les interfaces reseau
	de cette machine".
	*/
	struct sockaddr_in server_addr;
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(port);
	server_addr.sin_addr.s_addr = INADDR_ANY;
	/*

	** bind() le socket dessus : associe le socket (socket_fd) a l'adresse/port decrits dans server_addr.
	** A partir de la le port est reserve pour ce programme.
	** Le cast (strcut sockaddr *) est necessaire car bind() est une fonction generique,
	ecrite avant que sockaddr_in n'existe. Elle attend le type generique sockaddr.
	*/
	int socket_bind = bind(_socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
	if (socket_bind == -1)
	{
		perror("bind");
		close(_socket_fd);
		throw std::runtime_error("bind failed");
	}

	/*
	** listen() : passe le socket en mode ecoute passive : il ne sert plus a envoyer/recevoir des donnees lui-meme,
	seulement a accepter des connexions entrantes.
	** SOMAXCONN : taille maxinmale de la file d'attente des connexions pas encore traitees par accept(). Utile si
	plusieurs clients arrivent en meme temps, avant que le programme n'ait eu le temps de les accepter un par un.
	*/
	int socket_listen = listen(_socket_fd, SOMAXCONN);
	if (socket_listen == -1)
	{
		perror("listen");
		close(_socket_fd);
		throw std::runtime_error("listen failed");
	}
}

Server::~Server()
{
	std::map<std::string, Channel*>::iterator itChannel;
	for (itChannel = _channels.begin(); itChannel != _channels.end();)
	{
		delete itChannel->second;
		itChannel++;
	}
	_channels.clear();
	std::map<int, Client*>::iterator itClient;
	for (itClient = _clients.begin(); itClient != _clients.end();)
	{
		close(itClient->first);
		delete itClient->second;
		itClient++;
	}
	close(_socket_fd);
}

void Server::run()
{
	std::signal(SIGINT, handlerSigInt);

	/*
	** Ignorer le signal SIGPIPE de facon globale :
	** SIGPIPE = signal envoye par le systeme quand une tentative d'ecriture (send()) echoue,
	** par exemple sur une connexion qu'un client a fermee. Par defaut, il tue le programme.
	** Avec SIG_IGN, send() retourne simplement -1 au lieu de tuer le serveur.
	*/
	std::signal(SIGPIPE, SIG_IGN);

	/*
	** poll() et le tableau poll_fds : surveiller plusieurs clients sans bloquer.
	** poll() permet de surveiller plusieurs fd avec un seul appel, un seul thread, sans avoir a tester chacun un par un.
	Chaque fd surveillé est representé par une fiche struct pollfd avec 3 champs :
	fd : le fd a surveiller.
	events : ce qu'on demande a etre notifie (POLLIN = "previens moi quand il y a quelque chose a lire").
	revents : ce que le systeme remplit en retour apres poll() pour dire ce qui s'est reellement passé : (ex : POLLIN).
	** MAX_CLIENTS = 100 : taille du tableau (choix arbitraite pas imposé par le sujet).
	** nfsd : nombre de cases valides du tableau. Donc nfsd - 1 = nombre de clients connectes.
	** POLLIN = "le client ecrit quelque chose" si i != 0.
	Pour la case 0 (le socket d'écoute), POLLIN veut dire : "une nouvelle connexion attend".
	*/
	_poll_fds[0].fd = _socket_fd;
	_poll_fds[0].events = POLLIN;
	_nfsd = 1;

	/*
	** Ces deux variables sont reutilisees a chaque appel de accept() (plus loin dans la boucle)
	** client_addr : sera remplie avec l'adresse du client qui se connecte.
	** client_size : indique a accept() la taille disponible pour ecrire cette adresse (et accept() y ecrit en retour
	la taille reellement utilisee)
	*/
	struct sockaddr_in client_addr;
	socklen_t client_size = sizeof(client_addr);

	/*
	** accept() (bloquant: attend qu'un client arrive) cree un nouveau fd, dedie a la conversation avec ce client precis
	(il ne reutilise pas le socket d'ecoute). Le socket d'ecoute reste libre pour accepter d'autres clients, pendant
	que ce nouveau fd sert a parler avecjcelui-la. C'est une nouvelle connexion entre le client et le serveur.
	** Analogie: Decrocher un appel en attente, une nouvelle connexion s'ouvre entre le client et le serveur.
	*/

	/*
	** Resume : le socket d'ecoute attend passivement (via poll()). Quand une connexion arrive, accept() la recupere,
	cree un nouveau fd dedie a cette connexion client/serveur precise, et note au passage
	l'adresse de ce client dans client_addr
	*/

	/*
	** Boucle infinie.
	** poll() bloque (le -1 signifie "attends indefiniment") jusqu'a ce qu'au moins un des poll_fds ait un evenement.
	** Il remplit alors revents sur les fiches concernees (les fds), avec POLLIN (par exemple).
	** Ensuite c'est for qui parcourt tout le tableau pour repérer lesquelles ont POLLIN dans leur revents (c'est ce que
	fait & POLLIN)
	** CAS 1, i == 0 (dont i == socket d'ecoute) alors une nouvelle connexion attend d'etre acceptée.
	Si le tableau est plein (nfsd >= MAX_CLIENTS) : refus.
	Sinon il est range dans la premiere case libre, il est ajouté a map et nfsd est incrémenté.
	** CAS 2, i != 0
	recv() lit les donnees sur ce client precis, dans buffer. Son retour a 3 significations possibles :
	0 : le client a fermé proprement le connextion.
	-1 : erreur reseau
	valeur positive : des donnees ont bien ete recues. bytesReceived indique le nombre d'octets. On ajoute le caractere nul
	et on affiche le buffer
	*/
	while (g_sigInt == 0)
	{
		/*
		** Je mets a jour les events de tous les clients connectés avant poll() (le mise en attente) :
		a POLLIN si il n'y a pas de messages en attente sinon a POLLIN | POLLOUT
		** POLLIN dans events = "je demande POLLIN dans events (est ce qu'il y a qqch a lire) ; poll() me repond POLLIN dans revents quand c'est vrai".
		** POLLOUT dans events = "(seulement si mon _sendBuffer contient qqch) je demande si je peux envoyer maintenant; poll() me repond POLLOUT dans revents quand le socket est pret a recevoir mes donnees".
		** - Moi : j'écris events (ce que je veux surveiller) avant l'appel à poll().
   		** - poll() : il écrit revents (ce qui s'est passé) pendant l'appel, puis me rend la main.
  		** - Moi : je lis revents après, dans mon for, pour décider quoi faire (recv(), send(), accept()).		
		** - POLLIN : tu veux toujours savoir si un client parle, il peut arriver à tout moment.
  		** - POLLOUT : tu n'as besoin de savoir « puis-je envoyer ? » que quand tu as quelque chose à envoyer. Sinon la question n'a pas d'intérêt, et le serveur tournerait à vide.
		*/
		for (int i = 1; i < _nfsd; i++)
		{
			/*
			** Limite du _sendBuffer : un client qui ne lit plus (suspendu avec ^Z, connexion tres lente) laisse
			son _sendBuffer grossir a chaque message relaye, car send() ne part plus. Sans limite, un client
			gele pendant qu'un autre flood un channel ferait grossir la memoire du serveur sans fin.
			** Si le _sendBuffer depasse SEND_BUFFER_LIMIT, on deconnecte ce client.
			** removeClient(i), i-- puis continue : le slot i contient maintenant un autre client.
			*/
			if (getClient(_poll_fds[i].fd)->getSendBuffer().size() > SEND_BUFFER_LIMIT)
			{
				std::cout << "client disconnected (send buffer full)" << std::endl;
				removeClient(i);
				i--;
				continue;
			}
			_poll_fds[i].events = POLLIN;
			if (!getClient(_poll_fds[i].fd)->getSendBuffer().empty())
			{
				_poll_fds[i].events = POLLIN | POLLOUT;
			}
		}
		int fds_ready = poll(_poll_fds, _nfsd, -1);
		if (fds_ready == -1)
		{
			if (g_sigInt != 0)
			{
				continue;
			}
			perror("poll");
			throw std::runtime_error("poll failed");
		}
		for (int i = 0; i < _nfsd; i++)
		{
			/*
			** POLLERR / POLLHUP / POLLNVAL : poll() les met dans revents même si on ne les a pas demandés.
			** POLLERR = erreur sur le socket, POLLHUP = l'autre côté a raccroché, POLLNVAL = fd invalide.
			** On ne traite que s'il n'y a PAS POLLIN : si POLLIN est là, le client a peut-être envoyé une
			dernière commande avant de partir. Le recv() plus bas la lira, puis renverra 0 ou -1, et le
			client sera retiré par ces branches.
			** i == 0 : c'est le socket d'écoute, pas un client. On ne peut pas le retirer : le serveur ne
			peut plus accepter personne, donc on arrête avec une exception (attrapée dans main).
			** Sinon : on retire le client, puis i-- et continue (le slot i contient maintenant un autre client).
			*/
			if ((_poll_fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) && !(_poll_fds[i].revents & POLLIN))
			{
				if (i == 0)
				{
					throw std::runtime_error("poll error on socket");
				}
				else
				{
					std::cout
						<< "client disconnected (poll error)"
						<< std::endl;
					removeClient(i);
					i--;
					continue;
				}
			}
			if (_poll_fds[i].revents & POLLIN)
			{
				if (i == 0)
				{
					int accept_fd = accept(_socket_fd, (struct sockaddr *)&client_addr, &client_size);
					/*
					** Si accept echoue, l'errur concerne seulement cette connexion entrante (client parti avant d'etre accpete, plus de fd dispo) :
					on affiche l'erreur et on passe au suivant (continue).
					*/
					if (accept_fd == -1)
					{
						perror("accept");
						continue;
					}
					if (_nfsd >= MAX_CLIENTS)
					{
						close(accept_fd);
						std::cout
							<< "error: max clients reached"
							<< std::endl;
					}
					else
					{
						std::string clientIp = inet_ntoa(client_addr.sin_addr);
						_poll_fds[_nfsd].fd = accept_fd;
						int socket_nonblock = fcntl(accept_fd, F_SETFL, O_NONBLOCK);
						if (socket_nonblock == -1)
						{
							perror("fcntl");
							close(accept_fd);
						}
						else
						{
							/*
							** On cree le Client et on le range dans le map _clients, avec son fd comme clé.
							*/
							Client *newClient = new Client(accept_fd);
							newClient->setHostname(clientIp);
							_clients[accept_fd] = newClient;
							_poll_fds[_nfsd].events = POLLIN;
							_poll_fds[_nfsd].revents = 0;
							_nfsd++;
							std::cout
								<< "client is connected"
								<< std::endl;
						}
					}
				}
				else
				{
					char buffer[1024];
					ssize_t bytesReceived = recv(_poll_fds[i].fd, buffer, sizeof(buffer) - 1, 0);
					if (bytesReceived <= 0)
					{
						if (bytesReceived == 0)
						{
							std::cout
								<< "client is disconnected"
								<< std::endl;
							removeClient(i);
							i--;
							/*
							** continue : on passe directement au client suivant du for.
							** Le client i vient d'être supprimé : le slot i contient maintenant l'ancien dernier client
							(ou n'existe plus si c'était le dernier). On ne doit plus utiliser _clients[i] dans ce tour
							(le POLLOUT plus bas lirait un pointeur déjà delete, ou traiterait deux fois le client déplacé).
							** i-- puis le i++ du for : on repasse sur le slot i au prochain tour pour traiter le client déplacé.
							*/
							continue;
						}
						else
						{
							std::cout
								<< "error: messgage reception failed"
								<< std::endl;
							removeClient(i);
							i--;
							continue;
						}
					}
					if (bytesReceived > 0)
					{
						/*
					 	** Il existe un constructeur de std::string qui prend un pointeur vers des donnees (buffer)
					  	et une longueur precise (bytesReceived), et qui construit une chaine contenant exactement les
					  	bytesReceived octets recus.
					  	** Donc appendToRecvBuffer concatene (append = ajoute a la fin de...) les nouvelles donnees recues.
					  	Il construit la chaine entiere avec les buffers recus (une commande peut arriver en plusieurs morceaux).
					  	** Ensuite, tant que le buffer contient un \n, on a une ligne complete : on store la position du \n.
					  	** On cherche \n et pas \r\n, car :
							- IRC (irssi, nc -C) termine une ligne par \r\n ;
							- nc sans -C (par exemple sur les PC de l'ecole) n'envoie que \n.
					  	Chercher \n marche dans les deux cas, parce que le \n est toujours le dernier caractere de la ligne.
					  	** On extrait la sous chaine du debut jusqu'au \n (exclu). Si la ligne venait d'un \r\n, il reste un
					  	\r colle a la fin : on le retire, sinon "PASS pass\r" ne serait pas reconnu comme une commande.
					  	** Le test !substr.empty() passe en premier : sur une ligne vide (le client a juste appuye sur Entree),
					  	length() - 1 serait un nombre enorme (type non signe) et lire a cet indice ferait planter le serveur.
					  	** On affiche la commande, on la traite avec handleCommand, puis on erase du buffer la ligne
					  	et son \n (pos + 1 caracteres). Ce qui suit (le debut d'une commande pas encore finie) reste dans le buffer.
					  	*/
						getClient(_poll_fds[i].fd)->appendToRecvBuffer(std::string (buffer, bytesReceived));
						size_t pos;
						while ((pos = getClient(_poll_fds[i].fd)->getRecvBuffer().find("\n")) != std::string::npos && !getClient(_poll_fds[i].fd)->getIsQuitting())
						{
							std::string substr = getClient(_poll_fds[i].fd)->getRecvBuffer().substr(0, pos);
							if (!substr.empty() && substr[substr.length() - 1] == '\r')
							{
								substr.erase(substr.length() - 1);
							}
							std::cout << "Command received: " << substr << std::endl;
							handleCommand(getClient(_poll_fds[i].fd), substr);
							getClient(_poll_fds[i].fd)->getRecvBuffer().erase(0, pos + 1);
						}
						/*
						** Ici on surveille le flag handleQuit
						** Si le flag est levé alors on retire le client ici.
						** i-- puis continue : le slot i contient maintenant un autre client, qu'il faut traiter.
						*/
						if (getClient(_poll_fds[i].fd)->getIsQuitting())
						{
							removeClient(i);
							i--;
							continue;
						}
						/*
						** Apres la boucle, _recvBuffer ne contient plus que le debut d'une ligne incomplete (pas de \n).
						** Si le morceau dépasse RECV_BUFFER_LIMIT, le client flood ou a planté en plein envoi : on le deconnecte, sinon le buffer grossirait sans limite.
						** RECV_BUFFER_LIMIT = 512 car c'est la taille max d'une ligne IRC.
						*/
						if (getClient(_poll_fds[i].fd)->getRecvBuffer().size() > RECV_BUFFER_LIMIT)
						{
							std::cout << "client disconnected (line too long)" << std::endl;
							removeClient(i);
							i--;
							continue;
						}
                    }
				}
			}
			/*
  			** POLLOUT dans revents : le socket de ce client est prêt à recevoir des données.
  			** On envoie alors ce qui attend dans son _sendBuffer (réponses du serveur, messages relayés).
  			** send() retourne le nombre d'octets réellement partis. Ça peut être moins que demandé
  			si le buffer d'envoi du système est presque plein : le reste ne doit pas être perdu.
  			** Donc on efface du _sendBuffer seulement les octets partis (erase(0, send_ret)) : ce qui
  			n'est pas parti sera renvoyé au prochain tour, tant que POLLOUT reste demandé.
  			** Si send() retourne -1, c'est une erreur : on n'efface rien (-1 ne peut pas servir de taille).
  			*/
			if (_poll_fds[i].revents & POLLOUT)
			{
				ssize_t send_ret = send(_poll_fds[i].fd, getClient(_poll_fds[i].fd)->getSendBuffer().c_str(), getClient(_poll_fds[i].fd)->getSendBuffer().length(), 0);
				if (send_ret == -1)
				{
					perror("send");
					std::cout
						<< "error: send failed"
						<< std::endl;
					removeClient(i);
					i--;
					continue;
				}
				else
				{
					getClient(_poll_fds[i].fd)->getSendBuffer().erase(0, send_ret);
				}
			}
		}
	}
}

Client* Server::getClient(int fd)
{
	/*
	** Retourne le Client dont le fd vaut fd, ou NULL s'il n'existe pas.
	** _clients est une map (fd -> Client*) : find(fd) renvoie un itérateur posé sur l'élément trouvé,
	ou _clients.end() (juste après le dernier élément) si la clé n'existe pas.
	** On utilise find() plutôt que _clients[fd] : operator[] crée une entrée NULL quand la clé est absente,
	ce qui fausserait la map sans que rien ne le signale.
	** it->second est la valeur de l'élément (le Client*), it->first serait la clé (le fd).
	*/
	std::map<int, Client*>::iterator it = _clients.find(fd);
	if (it == _clients.end())
		return (NULL);
	return (it->second);
}

/*
** On parcourt tous les channels : on y retire le client, et on supprime ceux qui deviennent vides.
** erase(it++) : on avance l'itérateur avant de supprimer, sinon il serait invalidé.
*/
void Server::removeClient(int i)
{
	/*
	** Retire le client du slot i :
	** 1. on le retire de tous les channels (et on supprime ceux qui deviennent vides) ;
	** 2. on libère l'objet Client, on retire sa clé de la map _clients, puis on ferme son fd ;
	** 3. on comble le trou de _poll_fds en y plaçant la dernière case (un tableau ne peut pas avoir de
	trou) et on décrémente _nfsd.
	** On sauvegarde le fd AVANT l'échange : après, _poll_fds[i].fd est celui d'un autre client.
	*/
	std::map<std::string, Channel*>::iterator it;
	for (it = _channels.begin(); it != _channels.end();)
	{
		it->second->removeMember(_poll_fds[i].fd);
		if (it->second->getMemberCount() == 0)
		{
			delete it->second;
			_channels.erase(it++);
		}
		else
		{
			it++;
		}
	}
	int fd_client = _poll_fds[i].fd;
	delete getClient(fd_client);
	_clients.erase(fd_client);
	close(fd_client);
	_poll_fds[i] = _poll_fds[_nfsd - 1];
	_nfsd--;
}

std::vector<Channel*> Server::getChannelsForClient(Client *client)
{
	std::vector<Channel*> clientChannels;

	for (std::map<std::string, Channel*>::iterator it = _channels.begin(); it != _channels.end(); ++it)
	{
		if (it->second->hasMember(client))
		{
			clientChannels.push_back(it->second);
		}
	}
	return (clientChannels);
}
