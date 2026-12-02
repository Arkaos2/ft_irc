#include "../../include/include.hpp"
#include "../../include/server.hpp"

// MODE #chan                    -> affiche les modes du channel
// MODE #chan +-itkol [params]   -> change les modes (operateur obligatoire)
//   i : sur invitation seulement     t : seul un operateur change le topic
//   k : mot de passe (+k cle / -k)   o : donne/retire operateur (+o pseudo / -o pseudo)
//   l : limite d'utilisateurs (+l nombre / -l)
void	Server::cmd_mode(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "461", "MODE", "Not enough parameters");
		return ;
	}
	std::string	name = cmd.params[0];

	if (name.empty() || name[0] != '#')
		return ;
	if (this->all_channel.count(name) == 0)
	{
		reply(client, "403", name, "No such channel");
		return ;
	}
	Channel	&channel = this->all_channel[name];

	//check les modes actifs sur le #channel
	if (cmd.params.size() == 1)
	{
		std::string			modes = "+";
		std::ostringstream	args;

		if (channel.invite_only)
			modes += "i";
		if (channel.topic_restricted)
			modes += "t";
		if (!channel.key.empty())
		{
			modes += "k";
			args << " " << channel.key;
		}
		if (channel.limit != 0)
		{
			modes += "l";
			args << " " << channel.limit;
		}
		client.outbuffer += ":ircserv 324 " + client.nickname + " " + name + " " + modes + args.str() + "\r\n";
		return ;
	}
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
	const std::string	&modestring = cmd.params[1];
	size_t				next = 2;		// prochain parametre a consommer
	bool				adding = true;
	char				last_sign = 0;	// dernier signe ecrit dans changes
	std::string			changes;		// ex: "+it-k"
	std::string			changes_args;	// ex: " cle bob"

	for (size_t i = 0; i < modestring.size(); i++)
	{
		char	c = modestring[i];
		std::string	arg;

		if (c == '+' || c == '-')
		{
			adding = (c == '+');
			continue ;
		}
		if (c == 'i')
			channel.invite_only = adding;
		else if (c == 't')
			channel.topic_restricted = adding;
		else if (c == 'k' && !adding)
			channel.key.clear();
		else if (c == 'l' && !adding)
			channel.limit = 0;
		else if (c == 'k' || c == 'l' || c == 'o')
		{
			if (next >= cmd.params.size() || cmd.params[next].empty())
			{
				reply(client, "461", "MODE", "Not enough parameters");
				continue ;
			}
			arg = cmd.params[next++];
			if (c == 'k')
				channel.key = arg;
			else if (c == 'l')
			{
				long	n = std::atol(arg.c_str());

				if (arg.size() > 9 || arg.find_first_not_of("0123456789") != std::string::npos || n <= 0)
					continue ;
				channel.limit = n;
			}
			else
			{
				Client	*target = this->find_client(arg);

				if (target == NULL)
				{
					reply(client, "401", arg, "No such nick/channel");
					continue ;
				}
				if (channel.members.count(target->fd) == 0)
				{
					reply(client, "441", arg + " " + name, "They aren't on that channel");
					continue ;
				}
				if (adding)
					channel.ops.insert(target->fd);
				else
					channel.ops.erase(target->fd);
			}
		}
		else
		{
			reply(client, "472", std::string(1, c), "is unknown mode char to me");
			continue ;
		}
		// le changement a ete applique : on l'ajoute au message a diffuser
		char	sign = adding ? '+' : '-';

		if (sign != last_sign)
		{
			changes += sign;
			last_sign = sign;
		}
		changes += c;
		if (!arg.empty())
			changes_args += " " + arg;
	}
	if (!changes.empty())
		this->send_channel(name, prefix_of(client) + " MODE " + name + " " + changes + changes_args + "\r\n", -1);
}