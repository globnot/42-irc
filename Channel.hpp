#ifndef CHANNEL_HPP
# define CHANNEL_HPP

# include <string>
# include <map>
# include "Client.hpp"

class Channel
{
	public:
		Channel(const std::string &name);
		~Channel();

		std::string	getName() const;
		std::string	getTopic() const;

		void	setTopic(const std::string &topic);

		void	addMember(Client *client);
		void	removeMember(int fd);
		bool	hasMember(Client *client) const;

		void	addOperator(Client *client);
		void	removeOperator(int fd);
		bool	isOperator(Client *client) const;
		const std::map<int, Client*>	 &getMembers() const;

		void	broadcast(const std::string &message, Client *sender = NULL);
		size_t	getMemberCount() const;

	private:
		std::string				_name;
		std::string				_topic;
		std::map<int, Client*>	_members;
		std::map<int, Client*>	_operators;

		Channel(const Channel &src);
		Channel	&operator=(const Channel &rhs);
};

#endif
