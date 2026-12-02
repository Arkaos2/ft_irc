#include "../include/server.hpp"

// envoie ":ircserv <code> <nick> [args] :<text>" au client
void	reply(Client &client, const std::string &code, const std::string &args, const std::string &text)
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
	std::string	prefix_of(const Client &client)
{
	return (":" + client.nickname + "!" + client.username + "@" + client.hostname);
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
	else if (cmd.name == "PONG")
		return ;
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
