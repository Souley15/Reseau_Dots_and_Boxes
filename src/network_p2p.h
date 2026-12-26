#ifndef NETWORK_P2P_H
#define NETWORK_P2P_H

#include <stdint.h>

#define P2P_DEFAULT_PORT 5000
#define P2P_BUFFER_SIZE 1024

/* Création du socket d'écoute */
int p2p_create_listener(uint16_t port);

/* Acceptation d'un autre pair */
int p2p_accept_peer(int listener_fd);

/* Connexion vers un autre pair */
int p2p_connect_peer(const char *ip, uint16_t port);

/* Communication */
int p2p_send_message(int socket_fd, const char *message);
int p2p_receive_message(int socket_fd, char *buffer, int buffer_size);

/* Fermeture */
void p2p_close_socket(int socket_fd);

#endif
