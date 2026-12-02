#ifndef CLIENT
# define CLIENT
# include "include.hpp"

class Client
{
public:
	int			fd;
	std::string	hostname;
	std::string	nickname;
	std::string	username;
	std::string	inbuffer;	// ce qu'on a recu
	std::string	outbuffer;	// ce qu'il reste a envoyer
	bool		password_given;
	bool		registered;
	bool		quitting;	// a envoye QUIT, a fermer apres la commande
	std::string	quit_reason;
	
	int			last_input;
	bool		ping_send;
	int			ping_time;
	
	Client(int fd, std::string hostname);
	int		read_data();
	int		write_data();
	bool	get_line(std::string &line);
};

#endif
