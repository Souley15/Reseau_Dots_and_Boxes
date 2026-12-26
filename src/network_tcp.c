#include "network_tcp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

/* Crée une socket serveur et attend les connexions */
int tcp_create_server(uint16_t port)
{
    int server_fd;
    struct sockaddr_in address;
    int opt = 1;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("Erreur socket");
        return -1;
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("Erreur setsockopt");
        close(server_fd);
        return -1;
    }

    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        perror("Erreur bind");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, 5) < 0) {
        perror("Erreur listen");
        close(server_fd);
        return -1;
    }

    printf("Serveur TCP en attente sur le port %u...\n", port);

    return server_fd;
}


/* Accepte la connexion d'un autre joueur */
int tcp_accept_client(int server_fd)
{
    int client_fd;
    struct sockaddr_in client_address;
    socklen_t address_length = sizeof(client_address);

    client_fd = accept(server_fd,
                       (struct sockaddr *)&client_address,
                       &address_length);

    if (client_fd < 0) {
        perror("Erreur accept");
        return -1;
    }

    printf("Connexion reçue de %s\n",
           inet_ntoa(client_address.sin_addr));

    return client_fd;
}


/* Se connecte à un autre joueur */
int tcp_connect_to_server(const char *ip, uint16_t port)
{
    int socket_fd;
    struct sockaddr_in server_address;

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd < 0) {
        perror("Erreur socket");
        return -1;
    }

    memset(&server_address, 0, sizeof(server_address));

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);

    if (inet_pton(AF_INET, ip, &server_address.sin_addr) <= 0) {
        fprintf(stderr, "Adresse IP invalide : %s\n", ip);
        close(socket_fd);
        return -1;
    }

    if (connect(socket_fd,
                (struct sockaddr *)&server_address,
                sizeof(server_address)) < 0) {
        perror("Erreur connect");
        close(socket_fd);
        return -1;
    }

    printf("Connexion TCP établie avec %s:%u\n", ip, port);

    return socket_fd;
}


/* Envoie un message terminé par un retour à la ligne */
int tcp_send_message(int socket_fd, const char *message)
{
    size_t length = strlen(message);
    char *message_to_send = malloc(length + 2);

    if (message_to_send == NULL) {
        perror("Erreur allocation mémoire");
        return -1;
    }

    memcpy(message_to_send, message, length);
    message_to_send[length] = '\n';
    message_to_send[length + 1] = '\0';

    size_t total_sent = 0;

    while (total_sent < length + 1) {

        ssize_t sent = send(socket_fd,
                            message_to_send + total_sent,
                            length + 1 - total_sent,
                            0);

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("Erreur send");
            free(message_to_send);
            return -1;
        }

        if (sent == 0) {
            free(message_to_send);
            return -1;
        }

        total_sent += (size_t)sent;
    }

    free(message_to_send);
    return 0;
}


/* Reçoit un message jusqu'au retour à la ligne */
int tcp_receive_message(int socket_fd, char *buffer, int buffer_size)
{
    int i = 0;
    char c;

    if (buffer == NULL || buffer_size < 2) {
        return -1;
    }

    while (i < buffer_size - 1) {
        ssize_t received = recv(socket_fd, &c, 1, 0);

        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("Erreur recv");
            return -1;
        }

        if (received == 0) {
            if (i == 0) {
                return 0;
            }
            break;
        }

        if (c == '\n') {
            break;
        }

        buffer[i++] = c;
    }

    buffer[i] = '\0';

    return i;
}


/* Ferme une connexion */
void tcp_close_connection(int socket_fd)
{
    if (socket_fd >= 0) {
        close(socket_fd);
    }
}
