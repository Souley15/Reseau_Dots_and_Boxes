#ifndef NETWORK_TCP_H
#define NETWORK_TCP_H

#include <stdint.h>

#define TCP_PORT 5000
#define TCP_BUFFER_SIZE 1024

int tcp_create_server(uint16_t port);
int tcp_accept_client(int server_fd);
int tcp_connect_to_server(const char *ip, uint16_t port);

int tcp_send_message(int socket_fd, const char *message);
int tcp_receive_message(int socket_fd, char *buffer, int buffer_size);

void tcp_close_connection(int socket_fd);

#endif
