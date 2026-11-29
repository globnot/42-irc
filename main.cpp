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
	** std::istringstream : lit une chaine comme un flux, pour en extraire un entier avec >>.
	** iss >> port : la conversion échoue si aucun nombre ne peut être lu.
	** iss.eof() : vrai si toute la chaine a été lue. "8080abc" est donc refusé.
	** L'intervalle 0-65535 est vérifié juste après.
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
