#include "../../include/include.hpp"
#include "../../include/server.hpp"

// JOIN #channel (password if needed)
void	Server::cmd_join(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "461", "JOIN", "Not enough parameters");
		return ;
	}
	std::string	name = cmd.params[0];

	if (name.size() < 2 || name[0] != '#')
	{
		reply(client, "403", name, "No such channel");
		return ;
	}
	Channel	&channel = this->all_channel[name];

	if (channel.members.count(client.fd))
		return ;
	if (channel.members.empty())
		channel.ops.insert(client.fd);	// le premier arrive est operateur
	else if (channel.invite_only && channel.invited.count(client.fd) == 0)
	{
		reply(client, "473", name, "Cannot join channel (+i)");
		return ;
	}
	else if (!channel.key.empty() && (cmd.params.size() < 2 || cmd.params[1] != channel.key))
	{
		reply(client, "475", name, "Cannot join channel (+k)");
		return ;
	}
	else if (channel.limit != 0 && channel.members.size() >= channel.limit)
	{
		reply(client, "471", name, "Cannot join channel (+l)");
		return ;
	}
	channel.invited.erase(client.fd);	// l'invitation ne sert qu'une fois
	channel.members.insert(client.fd);
	this->send_channel(name, prefix_of(client) + " JOIN " + name + "\r\n", -1);

	// topic puis liste des membres (@ = operateur), necessaires au client
	if (!channel.topic.empty())
		reply(client, "332", name, channel.topic);
	std::string	names;
	for (std::set<int>::iterator it = channel.members.begin(); it != channel.members.end(); it++)
	{
		if (!names.empty())
			names += " ";
		if (channel.ops.count(*it))
			names += "@";
		names += this->all_client.find(*it)->second.nickname;
	}
	reply(client, "353", "= " + name, names);
	reply(client, "366", name, "End of /NAMES list");
}