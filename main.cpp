/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: aborda <aborda@student.42.fr>              +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/02 14:23:44 by aborda            #+#    #+#             */
/*   Updated: 2026/10/06 12:08:22 by aborda           ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <sys/socket.h>
#include <stdio.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main(int ac, char **av)
{
	(void) ac;
	(void) av;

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
	server_addr.sin_port = htons(6667);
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
	int accept_fd = accept(socket_fd, (struct sockaddr *)&client_addr, &client_size);
	if (accept_fd == -1)
	{
		perror("Accept fd error");
		close(socket_fd);
		return (1);
	}
}
