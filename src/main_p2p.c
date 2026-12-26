#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>

#include "game.h"
#include "network_p2p.h"

/* Choix de la taille de la grille */
static int choose_grid_size(void)
{
    int size;

    do {
        printf("\nChoisissez la taille de la grille (3, 4 ou 5) : ");

        if (scanf("%d", &size) != 1) {
            printf("Entrée invalide.\n");
            int c;
            while ((c = getchar()) != '\n' && c != EOF) { }
            size = 0;
        }
    } while (!game_is_valid_grid_size(size));

    return size;
}

/* Lecture d un coup au clavier */
/* Lecture d un coup au clavier */
static int read_move(char *orient, int *row, int *col)
{
    printf("\nEntrez votre coup (H ligne colonne ou V ligne colonne) : ");

    if (scanf(" %c %d %d", orient, row, col) != 3) {
        int c;
        while ((c = getchar()) != 10 && c != EOF) { }
        printf("Saisie invalide.\n");
        return 0;
    }

    if (*orient >= 97 && *orient <= 122) {
        *orient -= 32;
    }

    return 1;
}
/* Traitement d un coup reçu par TCP */
static int apply_received_move(GameState *game, int peer_fd, char *buffer)
{
    int player_id, row, col;
    char orient;

    if (sscanf(buffer, "MOVE %d %c %d %d",
               &player_id, &orient, &row, &col) != 4) {
        fprintf(stderr, "Message MOVE invalide.\n");
        return -1;
    }

    MoveStatus status = game_validate_move(
        game, player_id, orient, row, col);

    if (status != MOVE_OK) {
        fprintf(stderr, "Coup refusé : %s\n",
                game_move_status_str(status));
        return -1;
    }

    int closed = game_apply_move(game, player_id, orient, row, col);

    printf("\nCoup reçu du joueur %d : %c %d %d\n",
           player_id, orient, row, col);
    printf("Carrés fermés : %d\n", closed);

    game_render(game);

    char response[P2P_BUFFER_SIZE];
    snprintf(response, sizeof(response), "ACK %u",
             game_compute_hash(game));

    if (p2p_send_message(peer_fd, response) < 0) {
        fprintf(stderr, "Erreur lors de l envoi ACK.\n");
        return -1;
    }

    return 0;
}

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
    int grid_size;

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

    /* Négociation de la taille de la grille */
    char message[P2P_BUFFER_SIZE];

    if (ntohl(local_address.s_addr) < ntohl(peer_address.s_addr)) {
        grid_size = choose_grid_size();
        snprintf(message, sizeof(message), "GRID %d", grid_size);
        if (p2p_send_message(peer_fd, message) < 0) {
            fprintf(stderr, "Erreur lors de l envoi de la grille.\n");
            return EXIT_FAILURE;
        }
    } else {
        if (p2p_receive_message(peer_fd, message, sizeof(message)) <= 0 ||
            sscanf(message, "GRID %d", &grid_size) != 1 ||
            !game_is_valid_grid_size(grid_size)) {
            fprintf(stderr, "Taille de grille reçue invalide.\n");
            return EXIT_FAILURE;
        }
    }

    printf("Taille de grille choisie : %d x %d\n", grid_size, grid_size);

    GameState game;
    game_init(&game, grid_size);

    if (ntohl(local_address.s_addr) < ntohl(peer_address.s_addr)) {
        game_add_player(&game, local_name);
        game_add_player(&game, remote_name);
    } else {
        game_add_player(&game, remote_name);
        game_add_player(&game, local_name);
    }

    printf("Plateau initialisé !\n");
    printf("Hash initial : %u\n", game_compute_hash(&game));
    game_render(&game);

    /* Identification du joueur local */
    int local_id;

    if (ntohl(local_address.s_addr) < ntohl(peer_address.s_addr)) {
        local_id = 0;
    } else {
        local_id = 1;
    }

    printf("\nVous êtes le joueur %d : %s\n", local_id, local_name);
    printf("=============================\n");

    int game_error = 0;

    /* Boucle principale du jeu */
    while (!game_is_over(&game)) {

        if (game.current_turn == local_id) {

            /* C'est au joueur local de jouer */
            char orient;
            int row, col;
            MoveStatus status;

            printf("\nÀ votre tour, %s !\n", local_name);

            do {
                if (!read_move(&orient, &row, &col)) {
                    continue;
                }

                status = game_validate_move(
                    &game, local_id, orient, row, col);

                if (status != MOVE_OK) {
                    printf("Coup invalide : %s\n",
                           game_move_status_str(status));
                }

            } while (status != MOVE_OK);

            /* Préparation et envoi du coup */
            snprintf(message, sizeof(message),
                     "MOVE %d %c %d %d",
                     local_id, orient, row, col);

            if (p2p_send_message(peer_fd, message) < 0) {
                fprintf(stderr, "Erreur d'envoi du coup.\n");
                game_error = 1;
                break;
            }

            /* Application locale du coup */
            int closed = game_apply_move(
                &game, local_id, orient, row, col);

            if (closed < 0) {
                fprintf(stderr, "Erreur d'application du coup local.\n");
                game_error = 1;
                break;
            }

            printf("\nVous avez joué : %c %d %d\n",
                   orient, row, col);
            printf("Carrés fermés : %d\n", closed);

            game_render(&game);

            /* Attente de l'accusé de réception */
            char ack[P2P_BUFFER_SIZE];
            unsigned int remote_hash;

            int received_ack = p2p_receive_message(
                peer_fd, ack, sizeof(ack));

            if (received_ack <= 0 ||
                sscanf(ack, "ACK %u", &remote_hash) != 1) {
                fprintf(stderr, "ACK invalide ou absent.\n");
                game_error = 1;
                break;
            }

            /* Vérification de la synchronisation */
            uint32_t local_hash = game_compute_hash(&game);

            printf("Hash local  : %u\n", local_hash);
            printf("Hash distant : %u\n", remote_hash);

            if (local_hash != (uint32_t)remote_hash) {
                fprintf(stderr, "ERREUR : divergence des plateaux !\n");
                game_error = 1;
                break;
            }

            printf("Synchronisation confirmée.\n");

        } else {

            /* C'est au joueur distant de jouer */
            printf("\nEn attente du coup de l'adversaire (%s)...\n",
                   remote_name);

            int received_move = p2p_receive_message(
                peer_fd, message, sizeof(message));

            if (received_move <= 0) {
                fprintf(stderr, "Connexion perdue ou réception impossible.\n");
                game_error = 1;
                break;
            }

            if (apply_received_move(&game, peer_fd, message) < 0) {
                fprintf(stderr, "Impossible de traiter le coup reçu.\n");
                game_error = 1;
                break;
            }

            printf("Coup reçu et synchronisé.\n");
        }
    }

    /* Fin de partie */
    if (!game_error && game_is_over(&game)) {
        printf("\n===== FIN DE LA PARTIE =====\n");
        game_render_winners(&game);
    }

    /* Fermeture des sockets */
    p2p_close_socket(peer_fd);
    p2p_close_socket(listener_fd);

    return game_error ? EXIT_FAILURE : EXIT_SUCCESS;
}
