#include "../../include/include.hpp"
#include "../../include/server.hpp"

// QUIT [:raison] -> le client part ; la fermeture et le message aux autres
// sont faits par remove_client, juste apres la commande (voir handle_client)
void	Server::cmd_quit(Client &client, const Command &cmd)
{
	client.quitting = true;
	client.quit_reason = "Quit";
	if (!cmd.params.empty() && !cmd.params[0].empty())
		client.quit_reason = "Quit: " + cmd.params[0];
}