#include "../include/server.hpp"

volatile sig_atomic_t g_stop = 0;

Server::Server(int listen_fd, std::string password) : password(password), listen_fd(listen_fd)
{
	pollfd	p;

	p.fd = listen_fd;
	p.events = POLLIN;
	p.revents = 0;
	this->all_fd.push_back(p);
}

Server::~Server()
{
	for (size_t i = 0; i < this->all_fd.size(); i++)
		close(this->all_fd[i].fd);
}

void	Server::accept_client()
{
	sockaddr_in	addr;
	socklen_t	len = sizeof(addr);
	int			fd = accept(this->listen_fd, (sockaddr *)&addr, &len);
	pollfd		p;

	if (fd < 0)
		return ;
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		return ;
	}
	p.fd = fd;
	p.events = POLLIN;
	p.revents = 0;
	this->all_fd.push_back(p);
	this->all_client.insert(std::make_pair(fd, Client(fd, inet_ntoa(addr.sin_addr))));
}

// retire fd du channel, et supprime le channel s'il est vide
// (sinon il garderait son topic et ses modes pour le prochain qui le cree)
void	Server::leave_channel(const std::string &name, int fd)
{
	Channel	&channel = this->all_channel[name];

	channel.members.erase(fd);
	channel.ops.erase(fd);
	channel.invited.erase(fd);
	if (channel.members.empty())
		this->all_channel.erase(name);
}

// previent ceux qui partagent un channel (QUIT), puis ferme le client et le retire de ses channels
void	Server::remove_client(size_t i, const std::string &reason)
{
	int											fd = this->all_fd[i].fd;
	Client										&client = this->all_client.find(fd)->second;
	std::string									msg = ":" + client.nickname + "!" + client.username
													+ "@" + client.hostname + " QUIT :" + reason + "\r\n";
	std::set<int>								targets;
	std::map<std::string, Channel>::iterator	it;

	// chaque membre ne recoit le QUIT qu'une fois, meme s'il partage plusieurs channels
	for (it = this->all_channel.begin(); it != this->all_channel.end(); it++)
		if (it->second.members.count(fd))
			targets.insert(it->second.members.begin(), it->second.members.end());
	targets.erase(fd);
	for (std::set<int>::iterator t = targets.begin(); t != targets.end(); t++)
		this->all_client.find(*t)->second.outbuffer += msg;

	it = this->all_channel.begin();
	while (it != this->all_channel.end())
	{
		// on avance avant, car leave_channel peut supprimer le channel
		std::string	name = it->first;
		it++;
		this->leave_channel(name, fd);
	}
	close(fd);
	this->all_client.erase(fd);
	this->all_fd.erase(this->all_fd.begin() + i);
}

// envoie msg a tous les membres du channel sauf except_fd
void	Server::send_channel(const std::string &name, const std::string &msg, int except_fd)
{
	std::set<int>			&members = this->all_channel[name].members;
	std::set<int>::iterator	it;

	for (it = members.begin(); it != members.end(); it++)
		if (*it != except_fd)
			this->all_client.find(*it)->second.outbuffer += msg;
}

// cherche un client enregistre par son pseudo, NULL s'il n'existe pas
Client	*Server::find_client(const std::string &nick)
{
	std::map<int, Client>::iterator	it;

	for (it = this->all_client.begin(); it != this->all_client.end(); it++)
		if (it->second.registered && it->second.nickname == nick)
			return (&it->second);
	return (NULL);
}

// gere ce que poll() a signale pour le client i, retourne true si on l'a supprime
bool	Server::handle_client(size_t i)
{
	short	revents = this->all_fd[i].revents;
	Client	&client = this->all_client.find(this->all_fd[i].fd)->second;
	std::string	line;

	if (revents & POLLIN)
	{
		if (client.read_data() <= 0)
		{
			this->remove_client(i, "Connection closed");
			return (true);
		}
		while (client.get_line(line))
		{
			this->execute(client, line);
			client.last_input = time(NULL);
			client.ping_send = false;
			// QUIT : on ferme tout de suite, les lignes suivantes sont ignorees
			if (client.quitting)
			{
				this->remove_client(i, client.quit_reason);
				return (true);
			}
		}
	}
	if ((revents & POLLOUT) && client.write_data() <= 0)
	{
		this->remove_client(i, "Connection closed");
		return (true);
	}
	if (revents & (POLLHUP | POLLERR | POLLNVAL))
	{
		this->remove_client(i, "Connection closed");
		return (true);
	}
	return (false);
}

void	Server::loop()
{
	while (!g_stop)
	{
		// on ecoute POLLOUT seulement si on a quelque chose a envoyer
		for (size_t i = 1; i < this->all_fd.size(); i++)
		{
			this->all_fd[i].events = POLLIN;
			if (!this->all_client.find(this->all_fd[i].fd)->second.outbuffer.empty())
				this->all_fd[i].events = POLLIN | POLLOUT;
		}
		if (poll(&this->all_fd[0], this->all_fd.size(), 1000) < 0)
			continue ;
		if (this->all_fd[0].revents & POLLIN)
			this->accept_client();
		for (size_t i = 1; i < this->all_fd.size(); i++)
			if (this->handle_client(i))
				i--;
		this->check_timeouts();
	}
}


void Server::check_timeouts()
{
    for (size_t i = 1; i < this->all_fd.size(); i++)
    {
		time_t now = time(NULL);
        int fd = this->all_fd[i].fd;
        std::map<int, Client>::iterator it = this->all_client.find(fd);

        if (it == this->all_client.end())
            continue;

        Client &client = it->second;

        if (!client.ping_send && (now - client.last_input >= 60))
        {
            std::string pingMsg = "PING :ircserver\n";
            send(fd, pingMsg.c_str(), pingMsg.length(), 0);
            
            client.ping_send = true;
            client.ping_time = now;
        }
        else if (client.ping_send && (now - client.ping_time >= 30))
        {
			send(fd, "You have been disconnected due to inactivity", 44, 0);
            this->remove_client(i, "Ping timeout");
            i--;
        }
    }
}