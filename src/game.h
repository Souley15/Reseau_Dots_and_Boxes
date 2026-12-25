#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#define MIN_GRID_SIZE     3   /* 3x3 carrés (4x4 points, 9 carrés) */
#define DEFAULT_GRID_SIZE 4   /* 4x4 carrés (5x5 points, 16 carrés) */
#define MAX_GRID_SIZE     5   /* 5x5 carrés (6x6 points, 25 carrés) */

#define MIN_PLAYERS       2
#define MAX_PLAYERS       5
#define MAX_SPECTATORS    5
#define MAX_NAME_LEN      20
#define EMPTY_OWNER       -1

/* Codes de retour pour la validation d'un coup */
typedef enum {
    MOVE_OK = 0,
    MOVE_ERR_GAME_OVER,
    MOVE_ERR_NOT_YOUR_TURN,
    MOVE_ERR_BAD_ORIENT,
    MOVE_ERR_OUT_OF_BOUNDS,
    MOVE_ERR_ALREADY_TAKEN
} MoveStatus;

typedef struct {
    int id;
    char name[MAX_NAME_LEN + 1];
    int score;
} Player;

typedef struct {
    char name[MAX_NAME_LEN + 1];
} Spectator;

typedef struct {
    int grid_size; /* 3, 4 ou 5 carrés */

    int h_edges[MAX_GRID_SIZE + 1][MAX_GRID_SIZE]; /* -1 libre, sinon id du joueur */
    int v_edges[MAX_GRID_SIZE][MAX_GRID_SIZE + 1]; /* -1 libre, sinon id du joueur */
    int boxes[MAX_GRID_SIZE][MAX_GRID_SIZE];       /* -1 vide,  sinon id du joueur */

    Player players[MAX_PLAYERS];
    int num_players;

    Spectator spectators[MAX_SPECTATORS];
    int num_spectators;

    int current_turn;
    int completed_boxes;
    uint32_t move_seq;
} GameState;

/* Initialisation et gestion des participants */
bool game_is_valid_grid_size(int grid_size);
void game_init(GameState *state, int grid_size);
bool game_is_name_taken(const GameState *state, const char *name);
bool game_add_player(GameState *state, const char *name);
bool game_add_spectator(GameState *state, const char *name);
void game_reset_for_rematch(GameState *state);

/* Règles et exécution d'un coup */
MoveStatus game_validate_move(const GameState *state, int player_id,
                              char orient, int row, int col);
const char *game_move_status_str(MoveStatus status);
int game_apply_move(GameState *state, int player_id,
                    char orient, int row, int col);
bool game_is_over(const GameState *state);

/* Gagnants et cohérence réseau */
int game_get_winners(const GameState *state, int winners_out[MAX_PLAYERS]);
uint32_t game_compute_hash(const GameState *state);

/* Affichage terminal */
void game_render(const GameState *state);
void game_render_winners(const GameState *state);

#endif /* GAME_H */
