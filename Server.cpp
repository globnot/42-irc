/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: aborda </var/spool/mail/globnot>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/19 23:38:16 by aborda            #+#    #+#             */
/*   Updated: 2026/10/19 23:38:16 by aborda           ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Server.hpp"

#include <cstdio>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

Server::Server(int port, const std::string &password) :
	_port(port),
	_password(password),
	/*
	** Creer un socket TCP (une prise (relie a rien pour l'instant) capable d'envoyer/recevoir des donnees).
	** AF_INET : on veut une adresse IPv4.
	** SOCK_STREAM : on veut une connextion en mode flux fiable et ordonne (TCP).
	** 0 : laisse le systeme choisir automatiquement le protocole par defaut (TCP ici).
	** Retour : un fd representant le socket.
	*/
	_socket_fd(socket(AF_INET, SOCK_STREAM, 0))
{
	if (_socket_fd == -1)
	{
		perror("socket");
		throw std::runtime_error("socket creation failed");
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
	close(_socket_fd);
}

void Server::run()
{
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
	while (true)
	{
		int fds_ready = poll(_poll_fds, _nfsd, -1);
		if (fds_ready == -1)
		{
			perror("poll");
			throw std::runtime_error("poll failed");
		}
		for (int i = 0; i < _nfsd; i++)
		{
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
						_poll_fds[_nfsd].events = POLLIN;
						_nfsd++;
						std::cout
							<< "client is connected"
							<< std::endl;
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
							close(_poll_fds[i].fd);
							_poll_fds[i] = _poll_fds[_nfsd - 1];
							_nfsd--;
							i--;
						}
						else
						{
							std::cout
								<< "error: messgage reception failed"
								<< std::endl;
							close(_poll_fds[i].fd);
							_poll_fds[i] = _poll_fds[_nfsd - 1];
							_nfsd--;
							i--;
						}
					}
					if (bytesReceived > 0)
					{
						buffer[bytesReceived] = '\0';
						std::cout
							<< buffer;
					}
				}
			}
		}
	}
}
