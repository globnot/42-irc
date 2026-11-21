#ifndef CHANNEL_HPP
# define CHANNEL_HPP

# include <string>
# include <map>
# include <cstddef>
# include "Client.hpp"

class Channel
{
	public:
		Channel(const std::string &name);
		~Channel();

		std::string	getName() const;
		std::string	getTopic() const;

		void	setTopic(const std::string &topic);
	
		bool		isInviteOnly() const;
		void		setInviteOnly(bool inviteOnly);

		bool		isTopicRestricted() const;
		void		setTopicRestricted(bool topicRestricted);

		bool		hasKey() const;
		std::string	getKey() const;
		void		setKey(const std::string &key);
		void		clearKey();

		bool		hasUserLimit() const;
		size_t		getUserLimit() const;
		void		setUserLimit(size_t limit);
		void		clearUserLimit();
		void		addMember(Client *client);
		void		removeMember(int fd);
		bool		hasMember(Client *client) const;

		void	addOperator(Client *client);
		void	removeOperator(int fd);
		bool	isOperator(Client *client) const;
		const std::map<int, Client*>	 &getMembers() const;

		void	broadcast(const std::string &message, Client *sender = NULL);
		size_t	getMemberCount() const;

	private:
		std::string				_name;
		std::string				_topic;
		bool					_inviteOnly;
		bool					_topicRestricted;
		std::string				_key;
		bool					_hasKey;
		size_t					_userLimit;
		bool					_hasUserLimit;
		std::map<int, Client*>	_members;
		std::map<int, Client*>	_operators;

		Channel(const Channel &src);
		Channel	&operator=(const Channel &rhs);
};

#endif
