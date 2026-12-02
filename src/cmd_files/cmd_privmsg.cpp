#include "../../include/include.hpp"
#include "../../include/server.hpp"


void	Server::cmd_privmsg(Client &client, const Command &cmd)
{
	if (cmd.params.empty() || cmd.params[0].empty())
	{
		reply(client, "411", "", "No recipient given (PRIVMSG)");
		return ;
	}
	if (cmd.params.size() < 2 || cmd.params[1].empty())
	{
		reply(client, "412", "", "No text to send");
		return ;
	}
	std::string	target = cmd.params[0];
	std::string	msg = prefix_of(client) + " PRIVMSG " + target + " :" + cmd.params[1] + "\r\n";

	if (target[0] == '#')
	{
		if (this->all_channel.count(target) == 0)
			reply(client, "403", target, "No such channel");
		else if (this->all_channel[target].members.count(client.fd) == 0)
			reply(client, "404", target, "Cannot send to channel");	// pas membre (ou kick)
		else
			this->send_channel(target, msg, client.fd);
		return ;
	}
	std::map<int, Client>::iterator	it;
	for (it = this->all_client.begin(); it != this->all_client.end(); it++)
	{
		if (it->second.registered && it->second.nickname == target)
		{
			it->second.outbuffer += msg;
			return ;
		}
	}
	reply(client, "401", target, "No such nick/channel");
}
