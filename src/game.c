#include "game.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Couleurs ANSI : J1 Jaune, J2 Rouge, J3 Bleu, J4 Vert, J5 Magenta */
#define ANSI_RESET "\033[0m"
#define ANSI_BOLD  "\033[1m"

static const char *PLAYER_COLORS[MAX_PLAYERS] = {
    "\033[1;33m", /* J1 : Jaune */
    "\033[1;31m", /* J2 : Rouge */
    "\033[1;34m", /* J3 : Bleu */
    "\033[1;32m", /* J4 : Vert */
    "\033[1;35m"  /* J5 : Magenta */
};

static void clear_board(GameState *state) {
    for (int r = 0; r <= MAX_GRID_SIZE; r++) {
        for (int c = 0; c < MAX_GRID_SIZE; c++) {
            state->h_edges[r][c] = EMPTY_OWNER;
        }
    }
    for (int r = 0; r < MAX_GRID_SIZE; r++) {
        for (int c = 0; c <= MAX_GRID_SIZE; c++) {
            state->v_edges[r][c] = EMPTY_OWNER;
        }
    }
    for (int r = 0; r < MAX_GRID_SIZE; r++) {
        for (int c = 0; c < MAX_GRID_SIZE; c++) {
            state->boxes[r][c] = EMPTY_OWNER;
        }
    }
    state->completed_boxes = 0;
    state->move_seq = 0;
}

bool game_is_valid_grid_size(int grid_size) {
    return grid_size >= MIN_GRID_SIZE && grid_size <= MAX_GRID_SIZE;
}

void game_init(GameState *state, int grid_size) {
    memset(state, 0, sizeof(*state));
    state->grid_size = game_is_valid_grid_size(grid_size)
                           ? grid_size
                           : DEFAULT_GRID_SIZE;
    clear_board(state);
    state->current_turn = 0;
}

bool game_is_name_taken(const GameState *state, const char *name) {
    for (int i = 0; i < state->num_players; i++) {
        if (strcmp(state->players[i].name, name) == 0) {
            return true;
        }
    }
    for (int i = 0; i < state->num_spectators; i++) {
        if (strcmp(state->spectators[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

bool game_add_player(GameState *state, const char *name) {
    size_t len;
    if (!state || !name || state->num_players >= MAX_PLAYERS) {
        return false;
    }
    len = strlen(name);
    if (len == 0 || len > MAX_NAME_LEN || game_is_name_taken(state, name)) {
        return false;
    }

    int id = state->num_players;
    state->players[id].id = id;
    memcpy(state->players[id].name, name, len + 1);
    state->players[id].score = 0;
    state->num_players++;
    return true;
}

bool game_add_spectator(GameState *state, const char *name) {
    size_t len;
    if (!state || !name || state->num_spectators >= MAX_SPECTATORS) {
        return false;
    }
    len = strlen(name);
    if (len == 0 || len > MAX_NAME_LEN || game_is_name_taken(state, name)) {
        return false;
    }

    int idx = state->num_spectators;
    memcpy(state->spectators[idx].name, name, len + 1);
    state->num_spectators++;
    return true;
}

void game_reset_for_rematch(GameState *state) {
    int winners[MAX_PLAYERS];
    int nb_winners = game_get_winners(state, winners);
    int next_starter = (nb_winners > 0) ? winners[0] : 0;

    clear_board(state);
    for (int i = 0; i < state->num_players; i++) {
        state->players[i].score = 0;
    }
    state->current_turn = next_starter;
}

MoveStatus game_validate_move(const GameState *state, int player_id,
                              char orient, int row, int col) {
    int n = state->grid_size;

    if (game_is_over(state)) {
        return MOVE_ERR_GAME_OVER;
    }
    if (player_id < 0 || player_id >= state->num_players ||
        player_id != state->current_turn) {
        return MOVE_ERR_NOT_YOUR_TURN;
    }

    char o = (char)toupper((unsigned char)orient);
    if (o == 'H') {
        if (row < 0 || row > n || col < 0 || col >= n) {
            return MOVE_ERR_OUT_OF_BOUNDS;
        }
        if (state->h_edges[row][col] != EMPTY_OWNER) {
            return MOVE_ERR_ALREADY_TAKEN;
        }
    } else if (o == 'V') {
        if (row < 0 || row >= n || col < 0 || col > n) {
            return MOVE_ERR_OUT_OF_BOUNDS;
        }
        if (state->v_edges[row][col] != EMPTY_OWNER) {
            return MOVE_ERR_ALREADY_TAKEN;
        }
    } else {
        return MOVE_ERR_BAD_ORIENT;
    }

    return MOVE_OK;
}

const char *game_move_status_str(MoveStatus status) {
    switch (status) {
        case MOVE_OK:                return "Coup valide";
        case MOVE_ERR_GAME_OVER:     return "La partie est terminee";
        case MOVE_ERR_NOT_YOUR_TURN: return "Ce n'est pas votre tour";
        case MOVE_ERR_BAD_ORIENT:    return "Orientation invalide (utilisez H ou V)";
        case MOVE_ERR_OUT_OF_BOUNDS: return "Coordonnees hors de la grille";
        case MOVE_ERR_ALREADY_TAKEN: return "Ce trait est deja pose";
        default:                     return "Erreur inconnue";
    }
}

static bool try_claim_box(GameState *state, int br, int bc, int player_id) {
    int n = state->grid_size;
    if (br < 0 || br >= n || bc < 0 || bc >= n) {
        return false;
    }
    if (state->boxes[br][bc] != EMPTY_OWNER) {
        return false;
    }
    if (state->h_edges[br][bc] != EMPTY_OWNER &&
        state->h_edges[br + 1][bc] != EMPTY_OWNER &&
        state->v_edges[br][bc] != EMPTY_OWNER &&
        state->v_edges[br][bc + 1] != EMPTY_OWNER) {
        state->boxes[br][bc] = player_id;
        state->players[player_id].score++;
        state->completed_boxes++;
        return true;
    }
    return false;
}

/* Retourne le nombre de carrés fermés (0, 1 ou 2), ou -1 si le coup est invalide */
int game_apply_move(GameState *state, int player_id,
                    char orient, int row, int col) {
    if (game_validate_move(state, player_id, orient, row, col) != MOVE_OK) {
        return -1;
    }

    int closed = 0;
    char o = (char)toupper((unsigned char)orient);

    if (o == 'H') {
        state->h_edges[row][col] = player_id;
        if (try_claim_box(state, row - 1, col, player_id)) closed++;
        if (try_claim_box(state, row, col, player_id))     closed++;
    } else {
        state->v_edges[row][col] = player_id;
        if (try_claim_box(state, row, col - 1, player_id)) closed++;
        if (try_claim_box(state, row, col, player_id))     closed++;
    }

    state->move_seq++;

    /* Le joueur rejoue s'il a fermé au moins un carré */
    if (closed == 0) {
        state->current_turn = (state->current_turn + 1) % state->num_players;
    }

    return closed;
}

bool game_is_over(const GameState *state) {
    int total_boxes = state->grid_size * state->grid_size;
    return state->completed_boxes >= total_boxes;
}

int game_get_winners(const GameState *state, int winners_out[MAX_PLAYERS]) {
    if (state->num_players <= 0) {
        return 0;
    }

    int max_score = -1;
    int count = 0;

    for (int i = 0; i < state->num_players; i++) {
        if (state->players[i].score > max_score) {
            max_score = state->players[i].score;
        }
    }
    for (int i = 0; i < state->num_players; i++) {
        if (state->players[i].score == max_score) {
            winners_out[count++] = i;
        }
    }
    return count;
}

/* Empreinte FNV-1a 32 bits pour vérifier la cohérence des états entre pairs */
static void fnv1a_update(uint32_t *hash, const void *data, size_t len) {
    const uint8_t *bytes = (const uint8_t *)data;
    for (size_t i = 0; i < len; i++) {
        *hash ^= bytes[i];
        *hash *= 16777619u;
    }
}

uint32_t game_compute_hash(const GameState *state) {
    uint32_t hash = 2166136261u;

    fnv1a_update(&hash, &state->grid_size, sizeof(int));
    fnv1a_update(&hash, state->h_edges, sizeof(state->h_edges));
    fnv1a_update(&hash, state->v_edges, sizeof(state->v_edges));
    fnv1a_update(&hash, state->boxes, sizeof(state->boxes));
    for (int i = 0; i < state->num_players; i++) {
        fnv1a_update(&hash, &state->players[i].score, sizeof(int));
    }
    fnv1a_update(&hash, &state->num_players, sizeof(int));
    fnv1a_update(&hash, &state->current_turn, sizeof(int));
    fnv1a_update(&hash, &state->completed_boxes, sizeof(int));
    fnv1a_update(&hash, &state->move_seq, sizeof(uint32_t));

    return hash;
}

void game_render(const GameState *state) {
    int n = state->grid_size;

    printf("\n    ");
    for (int c = 0; c <= n; c++) {
        printf("%d    ", c);
    }
    printf("\n");

    for (int r = 0; r <= n; r++) {
        /* Ligne de points et arêtes horizontales */
        printf("%d   ", r);
        for (int c = 0; c <= n; c++) {
            printf("o");
            if (c < n) {
                int owner = state->h_edges[r][c];
                if (owner == EMPTY_OWNER) {
                    printf("    ");
                } else {
                    printf("%s----%s", PLAYER_COLORS[owner], ANSI_RESET);
                }
            }
        }
        printf("\n");

        /* Ligne d'arêtes verticales et contenu des carrés */
        if (r < n) {
            printf("    ");
            for (int c = 0; c <= n; c++) {
                int owner = state->v_edges[r][c];
                if (owner == EMPTY_OWNER) {
                    printf(" ");
                } else {
                    printf("%s|%s", PLAYER_COLORS[owner], ANSI_RESET);
                }

                if (c < n) {
                    int box_owner = state->boxes[r][c];
                    if (box_owner == EMPTY_OWNER) {
                        printf("    ");
                    } else {
                        printf("%s J%d %s", PLAYER_COLORS[box_owner],
                               box_owner + 1, ANSI_RESET);
                    }
                }
            }
            printf("\n");
        }
    }

    /* Tableau des scores */
    printf("\n" ANSI_BOLD "--- SCORES (grille %dx%d | coup #%u) ---" ANSI_RESET "\n",
           n, n, state->move_seq);
    for (int i = 0; i < state->num_players; i++) {
        const char *marker = (!game_is_over(state) && i == state->current_turn)
                                 ? " <-- A jouer"
                                 : "";
        printf("  %sJ%d%s %-*s : %2d pt(s)%s\n",
               PLAYER_COLORS[i], i + 1, ANSI_RESET,
               MAX_NAME_LEN, state->players[i].name,
               state->players[i].score, marker);
    }

    /* Spectateurs */
    printf("Spectateurs (%d) : ", state->num_spectators);
    if (state->num_spectators == 0) {
        printf("aucun\n");
    } else {
        for (int i = 0; i < state->num_spectators; i++) {
            printf("%s%s", state->spectators[i].name,
                   (i + 1 < state->num_spectators) ? ", " : "\n");
        }
    }
}

void game_render_winners(const GameState *state) {
    int winners[MAX_PLAYERS];
    int count = game_get_winners(state, winners);

    printf("\n" ANSI_BOLD "=== PARTIE TERMINEE ===" ANSI_RESET "\n");
    if (count == 1) {
        int id = winners[0];
        printf("Gagnant : %sJ%d (%s)%s avec %d point(s) !\n",
               PLAYER_COLORS[id], id + 1, state->players[id].name,
               ANSI_RESET, state->players[id].score);
    } else if (count > 1) {
        printf("Egalite entre : ");
        for (int i = 0; i < count; i++) {
            int id = winners[i];
            printf("%sJ%d (%s)%s%s",
                   PLAYER_COLORS[id], id + 1, state->players[id].name,
                   ANSI_RESET, (i + 1 < count) ? ", " : "");
        }
        printf(" avec %d point(s) !\n", state->players[winners[0]].score);
    }
}
