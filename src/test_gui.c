#include "game.h"
#include "gui.h"

#include <SDL2/SDL.h>
#include <stdio.h>

int main(void) {
    GameState g;
    game_init(&g, 4); /* Teste avec 3, 4 ou 5 */
    game_add_player(&g, "Alice");
    game_add_player(&g, "Bob");
    game_add_player(&g, "Chloe");
    game_add_spectator(&g, "Charlie");

    GuiContext *gui = gui_create("Dots and Boxes - Test SDL2", NULL);
    if (!gui) {
        return 1;
    }

    int running = 1;
    char status[128] = "";

    while (running) {
        /* En test local, le joueur actif joue dans la meme fenetre */
        GuiEvent ev = gui_poll_event(gui, &g, g.current_turn, false);

        switch (ev.type) {
            case GUI_EVENT_QUIT:
            case GUI_EVENT_REMATCH_NO:
                running = 0;
                break;

            case GUI_EVENT_MOVE: {
                int closed = game_apply_move(&g, g.current_turn,
                                             ev.orient, ev.row, ev.col);
                if (closed > 0) {
                    snprintf(status, sizeof(status),
                             "%d carre(s) ferme(s) ! Il rejoue.", closed);
                } else {
                    status[0] = '\0';
                }
                break;
            }

            case GUI_EVENT_REMATCH_YES:
                game_reset_for_rematch(&g);
                status[0] = '\0';
                break;

            case GUI_EVENT_NONE:
            default:
                break;
        }

        gui_render(gui, &g, g.current_turn, false, status);
        SDL_Delay(16);
    }

    gui_destroy(gui);
    return 0;
}
