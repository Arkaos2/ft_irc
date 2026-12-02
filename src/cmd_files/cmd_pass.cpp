#include "../../include/include.hpp"
#include "../../include/server.hpp"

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