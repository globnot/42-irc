#include "Server.hpp"
#include "Channel.hpp"

#include <cstdio>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <csignal>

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
	for (int i = 0; i < MAX_CLIENTS; ++i)
		_clients[i] = NULL;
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
	std::map<std::string, Channel*>::iterator it;
	for (it = _channels.begin(); it != _channels.end();)
	{
		delete it->second;
		it++;
	}
	_channels.clear();
	for (int i = 1; i < _nfsd; i++)
	{
		close(_poll_fds[i].fd);
		delete _clients[i];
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
	Sinon il est range dans la premiere case libre et nfsd est incrémenté.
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
			_poll_fds[i].events = POLLIN;
			if (!_clients[i]->getSendBuffer().empty())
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
					if (accept_fd == -1)
					{
						perror("accept");
						throw std::runtime_error("accept failed");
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
							** On assigne le pointeur de ce nouveau Client a la bonne case du tableau _clients declaré dans le hpp
							*/
							_clients[_nfsd] = new Client(accept_fd);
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
						Il construit la chaine entiere avec les buffers recus.
						** Ensuite on cherche si on a \r\n dans le buffer (ligne suivant et debut de ligne) et on store
						sa position
						** On extrait la sous chaine jusqu'a \r\n et on affiche.
						** On erase ce qu'on vient d'afficher du buffer.
						*/
						_clients[i]->appendToRecvBuffer(std::string (buffer, bytesReceived));
						size_t pos;
						while ((pos = _clients[i]->getRecvBuffer().find("\r\n")) != std::string::npos)
						{
							std::string substr = _clients[i]->getRecvBuffer().substr(0, pos);
							std::cout << "Command received: " << substr << std::endl;
							handleCommand(_clients[i], substr);
							_clients[i]->getRecvBuffer().erase(0, pos + 2);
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
				ssize_t send_ret = send(_poll_fds[i].fd, _clients[i]->getSendBuffer().c_str(), _clients[i]->getSendBuffer().length(), 0);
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
					_clients[i]->getSendBuffer().erase(0, send_ret);
				}
			}
		}
	}
}

/*
** Ici on close le _poll_fds du client qui se deconnecte.
** Donc on doit resyncroniser le tableau de poll_fds avec celui de _clients
** Un tableau ne peut pas avoir de "trou", donc on prends le dernier elements de chaque
tableau et on le place a la place de celui qu'on retire.
*/
void Server::removeClient(int i)
{
	/*
	** Une map est un dictionnaire dans lequel on range des valeurs que l'on peut retrouver par une clé.
	** std::string = la clé (ici le nom du channel).
	** Channel* = la valeur (ici un pointeur vers l'objet Channel).
	** iterator est un type defini a l'interieur de la classe map auquel on accede avec :: ;
	C'est un petit objet qui désigne un élément de la map, comme un doigt posé sur une ligne de registre.
	Utile ici car une map n'a pas de "case" contigue en memoire comme un tableau.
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
	close(_poll_fds[i].fd);
	delete _clients[i];
	_poll_fds[i] = _poll_fds[_nfsd - 1];
	_clients[i] = _clients[_nfsd - 1];
	_nfsd--;
	_clients[_nfsd] = NULL;
}
