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

#include "Server.hpp"

#include <iostream>
#include <sstream>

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
	/*
	** std::istringstream : transforme une chaine de caracteres en un flux qu'on peut lire avec >> pour en extraire un entier.
	** iss >> port : conversion en entier (echoue si av[1] ne commence pas par un chiffre).
	** iss.eof() rejete "8080abc" en verifiant que port termine bien pas un chiffre.
	*/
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

	try
	{
		Server server(port, password);
		server.run();
	}
	catch(const std::exception& e)
	{
		std::cerr << e.what() << '\n';
		return (1);
	}
}
