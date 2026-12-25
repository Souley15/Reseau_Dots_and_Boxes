#include "game.h"
#include <stdio.h>

int main(void) {
    GameState g;
    int size;
    printf("Taille de la grille (3, 4 ou 5) : ");
    if (scanf("%d", &size) != 1 || !game_is_valid_grid_size(size)) {
        size = DEFAULT_GRID_SIZE;
    }
    game_init(&g, size);
    game_add_player(&g, "Alice");
    game_add_player(&g, "Bob");
    game_add_spectator(&g, "Charlie");

    while (!game_is_over(&g)) {
        game_render(&g);
        char o;
        int r, c;
        printf("Coup de J%d (ex: H 0 0) : ", g.current_turn + 1);
        if (scanf(" %c %d %d", &o, &r, &c) != 3) {
            break;
        }
        MoveStatus st = game_validate_move(&g, g.current_turn, o, r, c);
        if (st != MOVE_OK) {
            printf("Erreur : %s\n", game_move_status_str(st));
            continue;
        }
        int closed = game_apply_move(&g, g.current_turn, o, r, c);
        if (closed > 0) {
            printf("%d carre(s) ferme(s) ! Il rejoue.\n", closed);
        }
    }

    game_render(&g);
    game_render_winners(&g);
    return 0;
}
