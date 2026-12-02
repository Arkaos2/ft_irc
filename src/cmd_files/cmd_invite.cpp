#include "../../include/include.hpp"
#include "../../include/server.hpp"

// INVITE pseudo #chan -> autorise pseudo a rejoindre #chan (utile en mode i)
// si le channel est en mode i, seul un operateur peut inviter
void	Server::cmd_invite(Client &client, const Command &cmd)
{
	if (cmd.params.size() < 2)
	{
		reply(client, "461", "INVITE", "Not enough parameters");
		return ;
	}
	std::string	nick = cmd.params[0];
	std::string	name = cmd.params[1];
	Client		*target = this->find_client(nick);

	if (target == NULL)
	{
		reply(client, "401", nick, "No such nick/channel");
		return ;
	}
	if (this->all_channel.count(name) == 0)
	{
		reply(client, "403", name, "No such channel");
		return ;
	}
	Channel	&channel = this->all_channel[name];

	if (channel.members.count(client.fd) == 0)
	{
		reply(client, "442", name, "You're not on that channel");
		return ;
	}
	if (channel.invite_only && channel.ops.count(client.fd) == 0)
	{
		reply(client, "482", name, "You're not channel operator");
		return ;
	}
	if (channel.members.count(target->fd))
	{
		reply(client, "443", nick + " " + name, "is already on channel");
		return ;
	}
	channel.invited.insert(target->fd);
	// 341 confirme a celui qui invite, la cible recoit le INVITE
	client.outbuffer += ":ircserv 341 " + client.nickname + " " + nick + " " + name + "\r\n";
	target->outbuffer += prefix_of(client) + " INVITE " + nick + " " + name + "\r\n";
}