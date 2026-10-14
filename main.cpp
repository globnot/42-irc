/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: aborda <aborda@student.42.fr>              +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/02 14:23:44 by aborda            #+#    #+#             */
/*   Updated: 2026/10/07 09:36:37 by aborda           ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <sys/socket.h>
#include <stdio.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <poll.h>
#include <sstream>

#define MAX_CLIENTS 100

int main(int ac, char **av)
{
	if (ac != 3)
	{
		std::cout
		<< "2 arguments required: port + password"
		<< std::endl;
		return (1);
	}

	int port;
	std::istringstream iss(av[1]);
	if (iss >> port && iss.eof())
	{
		std::cout
		<< "Conversion success: "
		<< port
		<< std::endl;
	}
	else
	{
		std::cout
		<< "Conversion error"
		<< std::endl;
		return (1);
	}
	if (port < 0 || port > 65535)
	{
		std::cout
		<< "Port out of range"
		<< std::endl;
		return (1);
	}

	std::string password = av[2];

	/*
	** Creer un socket TCP
	** Analogie: demander une prise téléphonique vierge au central
	** Resultat: cree un fd re presentant une prise reseau, reliée a rien pour le moment
	*/
	int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (socket_fd == -1)
		perror("Socket fd error");

	/*
	** Remplir un sockaddr_in (port + INADDR_ANY)
	** Analogie: rempir une fiche: je veux le numero 6667, sur toutes les lignes de l'immeuble
	** Resultat: Structure de donnees decrivant l'adresse/port voulus (rien ne se passe encore
	** sur le reseau)
	*/
	struct sockaddr_in server_addr;
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(port);
	server_addr.sin_addr.s_addr = INADDR_ANY;

	/*
	** bind() le socket dessus
	** Analogie: Brancher la prise sur ce numéro précis
	** Resultat: Associe le socket a cette adresse/port; ce port devient reserve pour ce programme
	*/
	int socket_bind = bind(socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
	if (socket_bind == -1)
	{
		perror("Socket bind error");
		close(socket_fd);
		return (1);
	}

	/*
	** listen()
	** Analogie: Dire au standard "je suis pret, mets les appels en attente si il y en a plsrs"
	** Resultat: Passe le socket en mode écoute, avec une file d'attente (backlog) pour les connexions
	** entrantes.
	*/
	int socket_listen = listen(socket_fd, SOMAXCONN);
	if (socket_listen == -1)
	{
		perror("Socket listen error");
		close(socket_fd);
		return (1);
	}

	/*
	** accept() (bloquant: attend qu'un client arrive)
	** Analogie: Decrocher un appel en attente
	** Resultat: Recupere une connexion en attente et retourne un nouveau fd dedie a cette conversation
	*/
	struct sockaddr_in client_addr;
	socklen_t client_size = sizeof(client_addr);

	/*
	** poll()
	** Analogie: Un agent de securite qui surveille plusieurs portes. Il attend et des qu'une
	** porte signale un passage, il le note sur sa liste.
	** Resultat: poll() bloque jusqu'a ce qu'au moins un descripteur de la liste soit pret,
	** puis remplit revents dans chaque fiche. Il faut ensuite parcourir la liste pour savoir lesquels
	** ont un evenement.
	*/
	struct pollfd poll_fds[MAX_CLIENTS];
	poll_fds[0].fd = socket_fd;
	poll_fds[0].events = POLLIN;
	int nfsd = 1;
	while (true)
	{
		int fds_ready = poll(poll_fds, nfsd, -1);
		if (fds_ready == -1)
		{
			perror("Poll error");
			close(socket_fd);
			return (1);
		}
		for (int i = 0; i < nfsd; i++)
		{
			if (poll_fds[i].revents & POLLIN)
			{
				if (i == 0)
				{
					int accept_fd = accept(socket_fd, (struct sockaddr *)&client_addr, &client_size);
					if (accept_fd == -1)
					{
						perror("Accept fd error");
						close(socket_fd);
						return (1);
					}
					if (nfsd >= MAX_CLIENTS)
					{
						close(accept_fd);
						std::cout
						<< "Caution: Max clients"
						<< std::endl;
					}
					else
					{
						poll_fds[nfsd].fd = accept_fd;
						poll_fds[nfsd].events = POLLIN;
						nfsd++;
						std::cout
						<< "Client is connected"
						<< std::endl;
					}
				}
				else
				{
					char buffer[1024];
					ssize_t bytesReceived = recv(poll_fds[i].fd, buffer, sizeof(buffer) - 1, 0);
					if (bytesReceived <= 0)
					{
						if (bytesReceived == 0)
						{
							std::cout
							<< "Client disconnected"
							<< std::endl;
							close(poll_fds[i].fd);
							poll_fds[i] = poll_fds[nfsd - 1];
							nfsd--;
							i--;
						}
						else
						{
							std::cout
							<< "Reception error"
							<< std::endl;
							close(poll_fds[i].fd);
							poll_fds[i] = poll_fds[nfsd - 1];
							nfsd--;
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

	close(socket_fd);
}
