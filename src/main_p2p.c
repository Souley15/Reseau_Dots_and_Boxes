#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>

#include "game.h"
#include "network_p2p.h"

int main(int argc, char *argv[])
{
    if (argc != 4) {
        printf("Utilisation : %s <IP_locale> <IP_pair> <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *local_ip = argv[1];
    const char *peer_ip = argv[2];
    int port = atoi(argv[3]);

    if (port <= 0 || port > 65535) {
        fprintf(stderr, "Erreur : port invalide.\n");
        return EXIT_FAILURE;
    }

    struct in_addr local_address;
    struct in_addr peer_address;

    if (inet_pton(AF_INET, local_ip, &local_address) != 1 ||
        inet_pton(AF_INET, peer_ip, &peer_address) != 1) {
        fprintf(stderr, "Erreur : adresse IP invalide.\n");
        return EXIT_FAILURE;
    }

    printf("=== Jeu Dots and Boxes - Mode P2P TCP ===\n");
    printf("Mon IP : %s\n", local_ip);
    printf("IP du pair : %s\n", peer_ip);

    /* Création du socket d'écoute */
    int listener_fd = p2p_create_listener((uint16_t)port);

    if (listener_fd < 0) {
        return EXIT_FAILURE;
    }

    /* Établissement de la connexion */
    int peer_fd;

    if (ntohl(local_address.s_addr) < ntohl(peer_address.s_addr)) {
        printf("Rôle : initiateur TCP.\n");
        peer_fd = p2p_connect_peer(peer_ip, (uint16_t)port);
    } else {
        printf("Rôle : attente de la connexion entrante.\n");
        peer_fd = p2p_accept_peer(listener_fd);
    }

    if (peer_fd < 0) {
        p2p_close_socket(listener_fd);
        return EXIT_FAILURE;
    }

    printf("Connexion P2P établie !\n");

    /* Saisie du pseudonyme local */
    char local_name[MAX_NAME_LEN + 1];
    char remote_name[P2P_BUFFER_SIZE];

    printf("\nEntrez votre pseudonyme : ");

    if (fgets(local_name, sizeof(local_name), stdin) == NULL) {
        fprintf(stderr, "Erreur de lecture du pseudonyme.\n");
        p2p_close_socket(peer_fd);
        p2p_close_socket(listener_fd);
        return EXIT_FAILURE;
    }

    local_name[strcspn(local_name, "\n")] = '\0';

    if (strlen(local_name) == 0) {
        fprintf(stderr, "Le pseudonyme ne peut pas être vide.\n");
        p2p_close_socket(peer_fd);
        p2p_close_socket(listener_fd);
        return EXIT_FAILURE;
    }

    /* Envoi du pseudonyme */
    if (p2p_send_message(peer_fd, local_name) < 0) {
        fprintf(stderr, "Erreur lors de l'envoi du pseudonyme.\n");
        p2p_close_socket(peer_fd);
        p2p_close_socket(listener_fd);
        return EXIT_FAILURE;
    }

    /* Réception du pseudonyme distant */
    int received = p2p_receive_message(
        peer_fd, remote_name, sizeof(remote_name));

    if (received <= 0 || received > MAX_NAME_LEN) {
        fprintf(stderr, "Erreur lors de la réception du pseudonyme.\n");
        p2p_close_socket(peer_fd);
        p2p_close_socket(listener_fd);
        return EXIT_FAILURE;
    }

    printf("\n===== JOUEURS CONNECTÉS =====\n");
    printf("Vous : %s\n", local_name);
    printf("Adversaire : %s\n", remote_name);
    printf("=============================\n");

    /* Fermeture des sockets */
    p2p_close_socket(peer_fd);
    p2p_close_socket(listener_fd);

    return EXIT_SUCCESS;
}
