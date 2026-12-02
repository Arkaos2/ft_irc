#include "../../include/include.hpp"
#include "../../include/server.hpp"

// pseudo valide : lettre ou special au debut, puis lettres, chiffres, specials ou '-'
static bool	valid_nick(const std::string &nick)
{
	const std::string	special = "[]\\`_^{|}";

	if (nick.empty() || nick.size() > 9)
		return (false);
	if (!std::isalpha(nick[0]) && special.find(nick[0]) == std::string::npos)
		return (false);
	for (size_t i = 1; i < nick.size(); i++)
		if (!std::isalnum(nick[i]) && special.find(nick[i]) == std::string::npos && nick[i] != '-')
			return (false);
	return (true);
}

void	Server::cmd_nick(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "431", "", "No nickname given");
		return ;
	}
	std::string	nick = cmd.params[0];

	if (!valid_nick(nick))
	{
		reply(client, "432", nick, "Erroneous nickname");
		return ;
	}
	if (nick == client.nickname)
		return ;
	std::map<int, Client>::iterator	it;
	for (it = this->all_client.begin(); it != this->all_client.end(); it++)
	{
		if (it->first != client.fd && it->second.nickname == nick)
		{
			reply(client, "433", nick, "Nickname is already in use");
			return ;
		}
	}
	if (client.registered)
	{
		// on previent le client et tous ceux qui partagent un channel avec lui (une seule fois chacun)
		std::string								msg = prefix_of(client) + " NICK :" + nick + "\r\n";
		std::set<int>							targets;
		std::map<std::string, Channel>::iterator	ch;

		targets.insert(client.fd);
		for (ch = this->all_channel.begin(); ch != this->all_channel.end(); ch++)
			if (ch->second.members.count(client.fd))
				targets.insert(ch->second.members.begin(), ch->second.members.end());
		for (std::set<int>::iterator t = targets.begin(); t != targets.end(); t++)
			this->all_client.find(*t)->second.outbuffer += msg;
	}
	client.nickname = nick;
}
