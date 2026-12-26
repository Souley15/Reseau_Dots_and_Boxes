#include "game.h"
#include "network_tcp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INPUT_SIZE 128


static int read_move(char *orient, int *row, int *col)
{
    char input[MAX_INPUT_SIZE];

    printf("Entrez votre coup (H ligne colonne ou V ligne colonne) : ");
    fflush(stdout);

    if (fgets(input, sizeof(input), stdin) == NULL) {
        return 0;
    }

    char extra;

    if (sscanf(input, " %c %d %d %c",
               orient, row, col, &extra) != 3) {
        printf("Format invalide. Exemple : H 1 2\n");
        return -1;
    }

    if (*orient >= 'a' && *orient <= 'z') {
        *orient = (char)(*orient - 'a' + 'A');
    }

    return 1;
}

static int apply_received_move(GameState *game, int socket_fd,
                               char *buffer)
{
    char orient;
    int row;
    int col;
    int player_id;

    if (sscanf(buffer, "MOVE %d %c %d %d",
               &player_id, &orient, &row, &col) != 4) {
        printf("Message MOVE invalide.\n");
        return 0;
    }

    /* Vérification de l'identité et du tour */
    if (player_id != game->current_turn) {
        printf("Erreur : joueur inattendu.\n");
        return 0;
    }

    /* Validation locale du coup */
    MoveStatus status = game_validate_move(
        game, player_id, orient, row, col
    );

    if (status != MOVE_OK) {
        printf("Coup adverse invalide : %s\n",
               game_move_status_str(status));
        return 0;
    }

    /* Application du coup */
    int closed = game_apply_move(
        game, player_id, orient, row, col
    );

    if (closed < 0) {
        return 0;
    }

    uint32_t hash = game_compute_hash(game);

    char response[TCP_BUFFER_SIZE];

    snprintf(response, sizeof(response), "ACK %u", hash);

    if (tcp_send_message(socket_fd, response) < 0) {
        printf("Erreur d'envoi ACK.\n");
        return 0;
    }

    printf("\nCoup reçu : %c %d %d\n", orient, row, col);
    printf("Carrés fermés : %d\n", closed);

    return 1;
}

int main(int argc, char *argv[])
{
    int is_server = 0;
    int socket_fd = -1;
    const char *server_ip = NULL;

    char local_name[MAX_NAME_LEN + 1];
    char remote_name[MAX_NAME_LEN + 1];
    GameState game;
    int grid_size = DEFAULT_GRID_SIZE;
  

    if (argc < 2) {
        printf("Utilisation :\n");
        printf("  Serveur : %s server\n", argv[0]);
        printf("  Client  : %s client <IP_SERVEUR>\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "server") == 0) {
        is_server = 1;
    }
    else if (strcmp(argv[1], "client") == 0) {
        if (argc < 3) {
            printf("Adresse IP du serveur manquante.\n");
            return EXIT_FAILURE;
        }

        server_ip = argv[2];
    }
    else {
        printf("Mode inconnu.\n");
        return EXIT_FAILURE;
    }

    if (is_server) {
        int server_fd = tcp_create_server(TCP_PORT);

        if (server_fd < 0) {
            return EXIT_FAILURE;
        }

        printf("En attente d'un autre joueur...\n");

        socket_fd = tcp_accept_client(server_fd);
        tcp_close_connection(server_fd);

        if (socket_fd < 0) {
            return EXIT_FAILURE;
        }
    }
    else {
        socket_fd = tcp_connect_to_server(server_ip, TCP_PORT);

        if (socket_fd < 0) {
            return EXIT_FAILURE;
        }
    }

    printf("\nConnexion établie !\n");

    printf("Entrez votre pseudonyme : ");

    if (fgets(local_name, sizeof(local_name), stdin) == NULL) {
        tcp_close_connection(socket_fd);
        return EXIT_FAILURE;
    }

    local_name[strcspn(local_name, "\n")] = '\0';

    if (strlen(local_name) == 0) {
        printf("Le pseudonyme ne peut pas être vide.\n");
        tcp_close_connection(socket_fd);
        return EXIT_FAILURE;
    }

    if (is_server) {
        /* L'hôte envoie son pseudonyme */
        if (tcp_send_message(socket_fd, local_name) < 0) {
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }

        /* L'hôte reçoit le pseudonyme du client */
        if (tcp_receive_message(socket_fd, remote_name,
                                 sizeof(remote_name)) <= 0) {
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }
    }
    else {
        /* Le client reçoit d'abord le pseudonyme de l'hôte */
        if (tcp_receive_message(socket_fd, remote_name,
                                 sizeof(remote_name)) <= 0) {
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }

        /* Puis il envoie son pseudonyme */
        if (tcp_send_message(socket_fd, local_name) < 0) {
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }
    }

    printf("\n--- Joueurs connectés ---\n");

    if (is_server) {
        printf("Joueur 1 (vous) : %s\n", local_name);
        printf("Joueur 2        : %s\n", remote_name);
    }
    else {
        printf("Joueur 1        : %s\n", remote_name);
        printf("Joueur 2 (vous) : %s\n", local_name);
    }
    
        /* Choix et transmission de la taille de la grille */
          int local_id = is_server ? 0 : 1;
    printf("DEBUG : is_server=%d, local_id=%d\n", is_server, local_id);
    if (is_server) {
        printf("\nChoisissez la taille de la grille (3, 4 ou 5) : ");

        char input[MAX_INPUT_SIZE];

	if (fgets(input, sizeof(input), stdin) == NULL ||
	    sscanf(input, "%d", &grid_size) != 1 ||
	    !game_is_valid_grid_size(grid_size)) {
            printf("Taille de grille invalide.\n");
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }

        char message[32];
        snprintf(message, sizeof(message), "GRID %d", grid_size);

        if (tcp_send_message(socket_fd, message) < 0) {
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }
    }
    else {
        char message[TCP_BUFFER_SIZE];

        if (tcp_receive_message(socket_fd, message, sizeof(message)) <= 0) {
            printf("Impossible de recevoir la taille de la grille.\n");
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }

        if (sscanf(message, "GRID %d", &grid_size) != 1 ||
            !game_is_valid_grid_size(grid_size)) {
            printf("Taille de grille reçue invalide.\n");
            tcp_close_connection(socket_fd);
            return EXIT_FAILURE;
        }
    }

    /* Initialisation du jeu sur les deux machines */
    game_init(&game, grid_size);
    
    printf("DEBUG : current_turn=%d, local_id=%d\n",
       game.current_turn, local_id);

    if (!game_add_player(&game, is_server ? local_name : remote_name) ||
        !game_add_player(&game, is_server ? remote_name : local_name)) {
        printf("Erreur lors de l'ajout des joueurs.\n");
        tcp_close_connection(socket_fd);
        return EXIT_FAILURE;
    }

    printf("\n--- Partie initialisée ---\n");
    printf("Grille : %d x %d\n", grid_size, grid_size);

    printf("Joueurs :\n");
    printf("  1. %s\n", game.players[0].name);
    printf("  2. %s\n", game.players[1].name);

    printf("Hash initial : %llu\n",
    (unsigned long long)game_compute_hash(&game));
    
    /* Boucle principale du jeu */
    while (!game_is_over(&game)) {

        printf("\n====================================\n");
        printf("             DOTS AND BOXES\n");
        printf("====================================\n");

        game_render(&game);

        printf("\nScores :\n");
        for (int i = 0; i < game.num_players; i++) {
            printf("%s : %d\n",
                   game.players[i].name,
                   game.players[i].score);
        }

        /* C'est notre tour */
        if (game.current_turn == local_id) {

            char orient;
            int row;
            int col;

            printf("\nC'est votre tour, %s !\n",
                   game.players[local_id].name);

            int result = read_move(&orient, &row, &col);

            if (result == 0) {
                printf("Fin de la saisie.\n");
                break;
            }

            if (result < 0) {
                continue;
            }

            /* Validation locale */
            MoveStatus status = game_validate_move(
                &game, local_id, orient, row, col
            );

            if (status != MOVE_OK) {
                printf("Coup invalide : %s\n",
                       game_move_status_str(status));
                continue;
            }

            /* Envoi du coup à l'adversaire */
            char message[TCP_BUFFER_SIZE];

            snprintf(message, sizeof(message),
                     "MOVE %d %c %d %d",
                     local_id, orient, row, col);

            if (tcp_send_message(socket_fd, message) < 0) {
                printf("Erreur lors de l'envoi du coup.\n");
                break;
            }

            /* Attente de la confirmation */
            char response[TCP_BUFFER_SIZE];

            if (tcp_receive_message(socket_fd, response,
                                    sizeof(response)) <= 0) {
                printf("Connexion interrompue.\n");
                break;
            }

            unsigned int remote_hash;

            if (sscanf(response, "ACK %u", &remote_hash) != 1) {
                printf("Réponse ACK invalide.\n");
                break;
            }

            /* Application locale après confirmation */
            int closed = game_apply_move(
                &game, local_id, orient, row, col
            );

            if (closed < 0) {
                printf("Erreur lors de l'application locale.\n");
                break;
            }

            uint32_t local_hash = game_compute_hash(&game);

            printf("\nCoup envoyé : %c %d %d\n",
                   orient, row, col);

            printf("Carrés fermés : %d\n", closed);

            printf("Hash local  : %u\n", local_hash);
            printf("Hash distant : %u\n", remote_hash);

            if (local_hash != remote_hash) {
                printf("\nERREUR : désynchronisation détectée !\n");
                break;
            }

            printf("Synchronisation vérifiée !\n");
        }

        /* C'est le tour de l'adversaire */
        else {

            char buffer[TCP_BUFFER_SIZE];

            printf("\nEn attente du coup de %s...\n",
                   game.players[game.current_turn].name);

            if (tcp_receive_message(socket_fd, buffer,
                                    sizeof(buffer)) <= 0) {
                printf("Connexion interrompue.\n");
                break;
            }

            if (!apply_received_move(&game, socket_fd, buffer)) {
                printf("Impossible de traiter le coup reçu.\n");
                break;
            }
        }
    }

    /* Fin de partie */
    if (game_is_over(&game)) {
        printf("\n====================================\n");
        printf("             FIN DE PARTIE\n");
        printf("====================================\n");

        game_render(&game);
        game_render_winners(&game);
    }

    tcp_close_connection(socket_fd);

    return EXIT_SUCCESS;
}
