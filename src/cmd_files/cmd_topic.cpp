#include "../../include/include.hpp"
#include "../../include/server.hpp"

// TOPIC #chan        -> affiche le topic
// TOPIC #chan :texte -> change le topic (operateur obligatoire si mode t)
void	Server::cmd_topic(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "461", "TOPIC", "Not enough parameters");
		return ;
	}
	std::string	name = cmd.params[0];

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
	if (cmd.params.size() == 1)
	{
		if (channel.topic.empty())
			reply(client, "331", name, "No topic is set");
		else
			reply(client, "332", name, channel.topic);
		return ;
	}
	if (channel.topic_restricted && channel.ops.count(client.fd) == 0)
	{
		reply(client, "482", name, "You're not channel operator");
		return ;
	}
	channel.topic = cmd.params[1];
	this->send_channel(name, prefix_of(client) + " TOPIC " + name + " :" + channel.topic + "\r\n", -1);
}