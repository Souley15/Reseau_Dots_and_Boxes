#ifndef GUI_H
#define GUI_H

#include "game.h"
#include <stdbool.h>

typedef struct GuiContext GuiContext;

typedef enum {
    GUI_EVENT_NONE = 0,
    GUI_EVENT_QUIT,
    GUI_EVENT_MOVE,
    GUI_EVENT_REMATCH_YES,
    GUI_EVENT_REMATCH_NO
} GuiEventType;

typedef struct {
    GuiEventType type;
    char orient; /* 'H' ou 'V' si GUI_EVENT_MOVE */
    int row;
    int col;
} GuiEvent;

/* Cree la fenetre SDL2. Si font_path vaut NULL, une police systeme est cherchee. */
GuiContext *gui_create(const char *title, const char *font_path);

/* Libere toutes les ressources SDL2. */
void gui_destroy(GuiContext *ctx);

/* Non-bloquant : lit les evenements souris/fenetre. */
GuiEvent gui_poll_event(GuiContext *ctx, const GameState *state,
                        int local_id, bool is_spectator);

/* Redessine la grille, les scores, les spectateurs et l'ecran de fin si terminee. */
void gui_render(GuiContext *ctx, const GameState *state,
                int local_id, bool is_spectator, const char *status_msg);

#endif /* GUI_H */
