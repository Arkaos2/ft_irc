#include "../../include/include.hpp"
#include "../../include/server.hpp"

// KICK #chan pseudo [:raison] -> ejecte pseudo du channel (operateur obligatoire)
void	Server::cmd_kick(Client &client, const Command &cmd)
{
	if (cmd.params.size() < 2)
	{
		reply(client, "461", "KICK", "Not enough parameters");
		return ;
	}
	std::string	name = cmd.params[0];
	std::string	nick = cmd.params[1];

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
	if (channel.ops.count(client.fd) == 0)
	{
		reply(client, "482", name, "You're not channel operator");
		return ;
	}
	Client	*target = this->find_client(nick);

	if (target == NULL)
	{
		reply(client, "401", nick, "No such nick/channel");
		return ;
	}
	if (channel.members.count(target->fd) == 0)
	{
		reply(client, "441", nick + " " + name, "They aren't on that channel");
		return ;
	}
	std::string	reason = client.nickname;

	if (cmd.params.size() > 2 && !cmd.params[2].empty())
		reason = cmd.params[2];
	// on previent tout le monde (la cible comprise) avant de la retirer
	this->send_channel(name, prefix_of(client) + " KICK " + name + " " + nick + " :" + reason + "\r\n", -1);
	this->leave_channel(name, target->fd);
}