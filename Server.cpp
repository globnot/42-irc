#include "Server.hpp"
#include "Channel.hpp"
#include "Client.hpp"

#include <arpa/inet.h>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

/*
** sig_atomic_t= un type d'entier prevu pour les signaux. Garanti que l'ecriture se fait d'un seul coup (contrairement a d'autres types de variables parfois).
** volatile = dit au compilo : cette variable peut changer a un moment imprevisible, donc relis la a chaque fois.
*/
volatile sig_atomic_t g_sigInt = 0;

/*
** Appelée par le système au Ctrl+C. Elle lève seulement le drapeau : la boucle de run()
	le voit, s'arrête, et le nettoyage se fait ensuite dans le destructeur.
*/
static void handlerSigInt(int signum)
{
	(void)signum;
	g_sigInt = 1;
}

Server::Server(int port, const std::string &password) :
	_port(port),
	_password(password),
	_name("ft_irc"),
	/*
	** Creer un socket TCP (une prise (relié à rien pour l'instant) capable d'envoyer/recevoir des donnees).
	** AF_INET : on veut une adresse IPv4.
	** SOCK_STREAM : on veut une connexion en mode flux fiable et ordonne (TCP).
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
		** std::runtime_error est une classe de la lib standard faite pour représenter une erreur lors de l'execution du programme.
		On l'utilise ici car on n'a pas notre propre classe d'exception custom.
		*/
		throw std::runtime_error("socket creation failed");
	}

	/*
	** Par defaut le socket est bloquant: si on appelle recv() et qu'il n'y a rien a lire, le programme se met en
	pause et attend. Avec 50 clients, un seul client silencieux pourrait bloquer le serveur.
	** Donc on applique fcntl avec O_NONBLOCK pour le rendre non-bloquant.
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
	** sin_port : le port sur lequel ecouter. htons() (host to network short) convertit le port dans l'ordre
	d'octets du reseau, pour que toutes les machines se comprennent quel que soit leur processeur.
	** sin_addr.s_addr : l'adresse IP sur laquelle ecouter. INADDR_ANY signifie "toutes les interfaces reseau
	de cette machine".
	*/
	struct sockaddr_in server_addr;
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(port);
	server_addr.sin_addr.s_addr = INADDR_ANY;

	/*
	** bind() : associe le socket (_socket_fd) à l'adresse et au port décrits dans server_addr.
		Le port est alors réservé pour ce programme.
	** Le cast (struct sockaddr *) est nécessaire car bind() sert à plusieurs familles d'adresses
		(IPv4, IPv6...) : elle attend le type générique sockaddr, et sizeof lui donne la taille réelle.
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
	** SOMAXCONN : taille maximale de la file d'attente des connexions pas encore traitees par accept(). Utile si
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

/*
** Nettoyage à l'arrêt : on libère les channels, puis on ferme et libère chaque client
	(it->first = fd, it->second = Client*), puis on ferme le socket d'écoute.
*/
Server::~Server()
{
	std::map<std::string, Channel *>::iterator itChannel;
	for (itChannel = _channels.begin(); itChannel != _channels.end();)
	{
		delete itChannel->second;
		itChannel++;
	}
	_channels.clear();
	std::map<int, Client *>::iterator itClient;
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
	/*
	** Au Ctrl+C (SIGINT), appeler handlerSigInt au lieu de tuer le programme.
	*/
	std::signal(SIGINT, handlerSigInt);

	/*
	** Ignorer le signal SIGPIPE de facon globale :
	** SIGPIPE = signal envoye par le systeme quand on ecrit (send()) sur une connexion
	fermee par l'autre cote. Par defaut, il tue le programme.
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
	** MAX_CLIENTS = 100 : taille du tableau (choix arbitraire pas imposé par le sujet).
	** La case 0 est le socket d'écoute, donc 99 clients au maximum.
	** nfsd : nombre de cases valides du tableau. Donc nfsd - 1 = nombre de clients connectes.
	** POLLIN sur un client (i != 0) = "il a envoyé des données, ou fermé la connexion".
	** POLLIN sur i == 0 (le socket d'écoute), veut dire : "une nouvelle connexion attend".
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
	** Resume : le socket d'ecoute attend passivement (via poll()). Quand une connexion arrive, accept() la recupere,
	cree un nouveau fd dedie a cette connexion client/serveur precise, et note au passage
	l'adresse de ce client dans client_addr
	*/

	/*
	** Boucle principale (tant que j'ai pas Ctrl-C).
	*/
	while (g_sigInt == 0)
	{
		/*
		** Avant poll(), je parametre events pour chaque client (poll() le lit) :
		- POLLIN : "previens moi si il y a quelque chose a lire" : toujours demandé, un client peut parler à tout moment.
		- POLLOUT : "previens moi quand je peux envoyer" : seulement si son _sendBuffer n'est pas vide. Un socket est presque toujours prêt
		à écrire : sans cette condition, poll() se réveillerait sans arrêt.
		** Pendant l'appel, poll() remplit revents. Je le lis ensuite dans le for.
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

		/*
		** poll() bloque (le -1 signifie "attends indefiniment") jusqu'a ce qu'au moins un des poll_fds ait un evenement.
		** Il remplit alors revents sur les fiches concernees (les fds), avec POLLIN (par exemple).
		** _poll_fds est un tableau de structures "pollfd", fourni par le systeme (#include <poll.h>). 
		*/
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

		/*
		** Ensuite le for parcourt les cases et lit leur revents : d'abord les erreurs, puis POLLIN (& POLLIN), puis POLLOUT.
		*/
		for (int i = 0; i < _nfsd; i++)
		{
			/*
			** POLLERR / POLLHUP / POLLNVAL : poll() les met dans revents même si on ne les a pas demandés.
			** POLLERR = erreur sur le socket, POLLHUP = l'autre côté a raccroché, POLLNVAL = fd invalide.
			** On ne traite que s'il n'y a PAS POLLIN : si POLLIN est là, le client a peut-être envoyé une
			dernière commande avant de partir. Le recv() plus bas lira les données ; à un tour suivant, il renverra 0 ou -1, et le
			client sera retiré par ces branches.
			*/
			if ((_poll_fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) && !(_poll_fds[i].revents & POLLIN))
			{
				/*
				** Si Socket d'écoute alors on lève une exception
				*/
				if (i == 0)
				{
					throw std::runtime_error("poll error on socket");
				}
				/*
				** Sinon on retire le client, puis i-- et continue (le slot i contient maintenant un autre client)
				*/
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
				/*
				** CAS 1, i == 0 (dont i == socket d'ecoute) alors une nouvelle connexion attend d'etre acceptée.
				** Si le tableau est plein (nfsd >= MAX_CLIENTS) : refus.
				** Sinon il est range dans la premiere case libre, il est ajouté à la map et nfsd est incrémenté.
				*/
				if (i == 0)
				{
					int accept_fd = accept(_socket_fd, (struct sockaddr *)&client_addr, &client_size);
					/*
					** Si accept echoue, l'erreur concerne seulement cette connexion entrante (client parti avant d'etre accepté, plus de fd dispo) :
					on affiche l'erreur et on passe au suivant (continue).
					*/
					if (accept_fd == -1)
					{
						perror("accept");
						continue;
					}
					/*
					** Plus de case libre : on referme aussitôt cette nouvelle connexion.
					*/
					if (_nfsd >= MAX_CLIENTS)
					{
						close(accept_fd);
						std::cout
							<< "error: max clients reached"
							<< std::endl;
					}
					else
					{
						/*
						** Adresse IP du client convertie en texte, enregistrée ensuite comme hostname.
						*/
						std::string clientIp = inet_ntoa(client_addr.sin_addr);
						_poll_fds[_nfsd].fd = accept_fd;
						/*
						** Ici on rend le socket client non bloquant
						*/
						int socket_nonblock = fcntl(accept_fd, F_SETFL, O_NONBLOCK);
						if (socket_nonblock == -1)
						{
							perror("fcntl");
							close(accept_fd);
						}
						else
						{
							/*
							** On cree le Client et on le range dans la map _clients, avec son fd comme clé.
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

				/*
				** CAS 2, i != 0 (il y a des donnees a lire)
				** recv() lit les donnees sur ce client precis, dans buffer. Son retour a 3 significations possibles :
				** 0 : le client a fermé proprement la connexion.
				** -1 : erreur reseau
				** valeur positive : des donnees ont bien ete recues. bytesReceived indique le nombre d'octets. On ajoute les octets au _recvBuffer puis
				** on traite la ligne complete
				*/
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
							** removeClient a mis l'ancien dernier client dans la case i (ou la case n'est plus utilisée).
							** On ne doit plus rien faire avec cette case dans cette itération : continue saute la suite,
								dont le bloc POLLOUT (il agirait sur le client déplacé, ou getClient renverrait NULL).
							** i-- annule le i++ du for : l'itération suivante traite la case i, avec le client déplacé.
							** break serait faux : il oublierait les cases restantes.
							*/
							continue;
						}
						else
						{
							std::cout
								<< "error: message reception failed"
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
						** Ensuite, tant que le buffer contient un \n, on a une ligne complete : on garde la position du \n.
						** On cherche \n et pas \r\n, car :
							- IRC (irssi, nc -C) termine une ligne par \r\n ;
							- nc sans -C (par exemple sur les PC de l'ecole) n'envoie que \n.
						Chercher \n marche dans les deux cas, parce que le \n est toujours le dernier caractere de la ligne.
						** On extrait la sous chaine du debut jusqu'au \n (exclu). Si la ligne venait d'un \r\n, il reste un
						\r colle a la fin : on le retire, sinon "PASS pass\r" ne serait pas reconnu comme une commande.
						** Le test !substr.empty() passe en premier : sur une ligne vide (le client a juste appuye sur Entree),
						length() - 1 serait un nombre enorme (type non signe) et lire a cet indice ferait planter le serveur.
						** Le while s'arrête aussi si le client a envoyé QUIT : les lignes suivantes ne sont pas traitées.
						** On affiche la commande, on la traite avec handleCommand, puis on erase du buffer la ligne
						et son \n (pos + 1 caracteres). Ce qui suit (le debut d'une commande pas encore finie) reste dans le buffer.
						*/

						/*
						** RESUME : appendToRecvBuffer concatene les buffers et handleCommand traite la commande des qu'une ligne est complete (\n)
						*/
						getClient(_poll_fds[i].fd)->appendToRecvBuffer(std::string(buffer, bytesReceived));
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
						** Si handleQuit a levé le drapeau _is_quitting, on retire le client ici, après la boucle de lecture.
						** i-- puis continue : la case i contient maintenant un autre client.
						** Ce test passe avant celui de la taille : après un QUIT, le buffer peut contenir des lignes
							complètes non lues, ce n'est pas une ligne trop longue.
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
			** Si revents contient POLLOUT, j'envoie avec send() le _sendBuffer de ce client.
			** send() retourne le nombre d'octets réellement partis, parfois moins que demandé : on efface
			seulement ceux-là. Le reste partira à un prochain tour (POLLOUT sera encore demandé).
			** Si send() retourne -1 : erreur sur ce client, on le retire (puis i-- et continue).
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

Client *Server::getClient(int fd)
{
	/*
	** Retourne le Client dont le fd vaut fd, ou NULL s'il n'existe pas.
	** _clients est une map (fd -> Client*) : find(fd) renvoie un itérateur posé sur l'élément trouvé,
	ou _clients.end() (juste après le dernier élément) si la clé n'existe pas.
	** On utilise find() plutôt que _clients[fd] : operator[] crée une entrée NULL quand la clé est absente,
	ce qui fausserait la map sans que rien ne le signale.
	** it->second est la valeur de l'élément (le Client*), it->first serait la clé (le fd).
	*/
	std::map<int, Client *>::iterator it = _clients.find(fd);
	if (it == _clients.end())
		return (NULL);
	return (it->second);
}

/*
** Retire le client du slot i :
** 1. on le retire de tous les channels, et on supprime ceux qui deviennent vides.
	erase(it++) avance l'itérateur avant la suppression, sinon il serait invalidé ;
** 2. on libère l'objet Client, on retire sa clé de la map _clients, puis on ferme son fd ;
** 3. on comble le trou de _poll_fds en y plaçant la dernière case (le tableau ne doit pas avoir de
	trou) et on décrémente _nfsd.
** On sauvegarde le fd AVANT l'échange : après, _poll_fds[i].fd est celui d'un autre client.
*/
void Server::removeClient(int i)
{
	std::map<std::string, Channel *>::iterator it;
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

std::vector<Channel *> Server::getChannelsForClient(Client *client)
{
	std::vector<Channel *> clientChannels;

	for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
	{
		if (it->second->hasMember(client))
		{
			clientChannels.push_back(it->second);
		}
	}
	return (clientChannels);
}
