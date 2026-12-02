#ifndef SERVER
# define SERVER
# include "include.hpp"
# include "client.hpp"
# include "command.hpp"
# include "channel.hpp"

class Server
{
private:
	std::string						password;
	int								listen_fd;
	std::vector<pollfd>				all_fd;
	std::map<int, Client>			all_client;
	std::map<std::string, Channel>	all_channel;	

	void	accept_client();
	void	remove_client(size_t i, const std::string &reason);
	bool	handle_client(size_t i);
	Client	*find_client(const std::string &nick);
	void	leave_channel(const std::string &name, int fd);
	void	send_channel(const std::string &name, const std::string &msg, int except_fd);
	void	check_timeouts();

	void	execute(Client &client, const std::string &line);
	void	try_register(Client &client);
	void	cmd_pass(Client &client, const Command &cmd);
	void	cmd_nick(Client &client, const Command &cmd);
	void	cmd_user(Client &client, const Command &cmd);
	void	cmd_join(Client &client, const Command &cmd);
	void	cmd_privmsg(Client &client, const Command &cmd);
	void	cmd_topic(Client &client, const Command &cmd);
	void	cmd_kick(Client &client, const Command &cmd);
	void	cmd_invite(Client &client, const Command &cmd);
	void	cmd_ping(Client &client, const Command &cmd);
	void	cmd_mode(Client &client, const Command &cmd);
	void	cmd_quit(Client &client, const Command &cmd);
public:
	Server(int listen_fd, std::string password);
	~Server();
	void	loop();
};

void			reply(Client &client, const std::string &code, const std::string &args, const std::string &text);
std::string		prefix_of(const Client &client);


#endif
