#include "../../include/include.hpp"
#include "../../include/server.hpp"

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