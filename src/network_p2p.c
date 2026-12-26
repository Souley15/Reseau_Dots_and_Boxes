#include "network_p2p.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

/* Création du socket d'écoute */
int p2p_create_listener(uint16_t port)
{
    int server_fd;
    int opt = 1;
    struct sockaddr_in address;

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

    printf("Écoute P2P active sur le port %u.\n", port);

    return server_fd;
}

/* Acceptation d'un autre pair */
int p2p_accept_peer(int listener_fd)
{
    int peer_fd;
    struct sockaddr_in peer_address;
    socklen_t address_length = sizeof(peer_address);

    peer_fd = accept(listener_fd,
                     (struct sockaddr *)&peer_address,
                     &address_length);

    if (peer_fd < 0) {
        if (errno != EINTR) {
            perror("Erreur accept");
        }
        return -1;
    }

    printf("Connexion entrante de %s\n",
           inet_ntoa(peer_address.sin_addr));

    return peer_fd;
}

/* Connexion vers un autre pair */
int p2p_connect_peer(const char *ip, uint16_t port)
{
    int socket_fd;
    struct sockaddr_in peer_address;

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd < 0) {
        perror("Erreur socket");
        return -1;
    }

    memset(&peer_address, 0, sizeof(peer_address));

    peer_address.sin_family = AF_INET;
    peer_address.sin_port = htons(port);

    if (inet_pton(AF_INET, ip, &peer_address.sin_addr) <= 0) {
        fprintf(stderr, "Adresse IP invalide : %s\n", ip);
        close(socket_fd);
        return -1;
    }

    if (connect(socket_fd,
                (struct sockaddr *)&peer_address,
                sizeof(peer_address)) < 0) {
        perror("Erreur connect");
        close(socket_fd);
        return -1;
    }

    printf("Connexion sortante vers %s:%u établie.\n",
           ip, port);

    return socket_fd;
}

/* Envoi d'un message terminé par un retour à la ligne */
int p2p_send_message(int socket_fd, const char *message)
{
    size_t length = strlen(message);
    char *data = malloc(length + 1);

    if (data == NULL) {
        perror("Erreur allocation mémoire");
        return -1;
    }

    memcpy(data, message, length);
    data[length] = '\n';

    size_t total_sent = 0;

    while (total_sent < length + 1) {
        ssize_t sent = send(socket_fd,
                            data + total_sent,
                            length + 1 - total_sent,
                            0);

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("Erreur send");
            free(data);
            return -1;
        }

        if (sent == 0) {
            free(data);
            return -1;
        }

        total_sent += (size_t)sent;
    }

    free(data);
    return 0;
}

/* Réception d'un message jusqu'au retour à la ligne */
int p2p_receive_message(int socket_fd, char *buffer, int buffer_size)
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

/* Fermeture d'une socket */
void p2p_close_socket(int socket_fd)
{
    if (socket_fd >= 0) {
        close(socket_fd);
    }
}
