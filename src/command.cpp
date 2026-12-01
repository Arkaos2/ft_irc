#include "../include/server.hpp"

// envoie ":ircserv <code> <nick> [args] :<text>" au client
static void	reply(Client &client, const std::string &code, const std::string &args, const std::string &text)
{
	std::string	nick = client.nickname;

	if (nick.empty())
		nick = "*";
	client.outbuffer += ":ircserv " + code + " " + nick + " ";
	if (!args.empty())
		client.outbuffer += args + " ";
	client.outbuffer += ":" + text + "\r\n";
}

// ":nick!user@host"
static std::string	prefix_of(const Client &client)
{
	return (":" + client.nickname + "!" + client.username + "@" + client.hostname);
}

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

Command::Command(const std::string &line)
{
	std::istringstream	iss(line);
	std::string			word;

	iss >> this->name;
	while (iss >> word)
	{
		// un mot qui commence par ':' prend tout le reste de la ligne
		if (word[0] == ':')
		{
			std::string rest;
			std::getline(iss, rest);
			this->params.push_back(word.substr(1) + rest);
			return ;
		}
		this->params.push_back(word);
	}
}

void	Server::cmd_pass(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "461", "PASS", "Not enough parameters");
		return ;
	}
	if (client.registered)
	{
		reply(client, "462", "", "You may not reregister");
		return ;
	}
	if (cmd.params[0] == this->password)
		client.password_given = true;
	else
		reply(client, "464", "", "Password incorrect");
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

// USER <username> <mode> <unused> :<realname>
void	Server::cmd_user(Client &client, const Command &cmd)
{
	if (cmd.params.size() < 4)
	{
		reply(client, "461", "USER", "Not enough parameters");
		return ;
	}
	if (client.registered)
	{
		reply(client, "462", "", "You may not reregister");
		return ;
	}
	client.username = cmd.params[0];
}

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

// QUIT [:raison] -> le client part ; la fermeture et le message aux autres
// sont faits par remove_client, juste apres la commande (voir handle_client)
void	Server::cmd_quit(Client &client, const Command &cmd)
{
	client.quitting = true;
	client.quit_reason = "Quit";
	if (!cmd.params.empty() && !cmd.params[0].empty())
		client.quit_reason = "Quit: " + cmd.params[0];
}

// PING :texte -> le client verifie que la connexion est vivante, on renvoie PONG
// (sans reponse, irssi/hexchat se deconnectent au bout de quelques minutes)
void	Server::cmd_ping(Client &client, const Command &cmd)
{
	if (cmd.params.empty())
	{
		reply(client, "409", "", "No origin specified");
		return ;
	}
	client.outbuffer += ":ircserv PONG ircserv :" + cmd.params[0] + "\r\n";
}

// quand PASS + NICK + USER sont faits, le client est enregistre
void	Server::try_register(Client &client)
{
	if (client.registered || !client.password_given)
		return ;
	if (client.nickname.empty() || client.username.empty())
		return ;
	client.registered = true;
	reply(client, "001", "", "Welcome to the IRC server " + prefix_of(client).substr(1));
}

void	Server::execute(Client &client, const std::string &line)
{
	Command	cmd(line);

	if (cmd.name.empty())
		return ;
	if (cmd.name == "PASS")
		this->cmd_pass(client, cmd);
	else if (cmd.name == "NICK")
		this->cmd_nick(client, cmd);
	else if (cmd.name == "USER")
		this->cmd_user(client, cmd);
	else if (cmd.name == "PING")
		this->cmd_ping(client, cmd);
	else if (cmd.name == "QUIT")
		this->cmd_quit(client, cmd);
	else if (!client.registered)
		reply(client, "451", "", "You have not registered");
	else if (cmd.name == "JOIN")
		this->cmd_join(client, cmd);
	else if (cmd.name == "PRIVMSG")
		this->cmd_privmsg(client, cmd);
	else if (cmd.name == "TOPIC")
		this->cmd_topic(client, cmd);
	else if (cmd.name == "KICK")
		this->cmd_kick(client, cmd);
	else if (cmd.name == "INVITE")
		this->cmd_invite(client, cmd);
	else if (cmd.name == "MODE")
		this->cmd_mode(client, cmd);
	else
		reply(client, "421", cmd.name, "Unknown command");
	this->try_register(client);
}
