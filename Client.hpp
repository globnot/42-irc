#ifndef CLIENT_HPP
# define CLIENT_HPP

# include <string>
# include <set>

class Client
{
	public:
		Client(int fd);
		~Client(void);

		int			getFd() const;
		std::string	getNickname() const;
		std::string	getUsername() const;
		std::string	getRealname() const;
		std::string	getHostname() const;
		bool		isRegistered() const;
		bool		getHasPass() const;
		bool		getIsQuitting() const;
		std::string	&getRecvBuffer();
		std::string	&getSendBuffer();

		void		setNickname(const std::string &nick);
		void		setUsername(const std::string &user);
		void		setRealname(const std::string &realname);
		void		setHostname(const std::string &hostname);
		void		setRegistered(bool status);
		void		setHasPass(bool hasPass);
		void		setIsQuitting(bool _is_quitting);

		void		appendToRecvBuffer(const std::string &str);
		void		appendToSendBuffer(const std::string &str);

		void		addInvite(const std::string &channelName);
		bool		isInvited(const std::string &channelName) const;
		void		removeInvite(const std::string &channelName);

	private:
		int			_fd;
		std::string	_nickname;
		std::string	_username;
		std::string	_realname;
		std::string	_hostname;
		bool		_is_registered;
		bool		_hasPass;
		/*
		** Vrai après un QUIT : run() retirera ce client après le traitement de la commande.
		*/
		bool		_is_quitting;
		std::string	_recvBuffer;
		std::string	_sendBuffer;
		std::set<std::string>	_invitedChannels;

		Client(const Client &src);
		Client	&operator=(const Client &rhs);
};

#endif
