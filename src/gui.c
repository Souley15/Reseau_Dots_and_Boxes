#include "gui.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN_WIDTH        920
#define WIN_HEIGHT       620
#define BOARD_AREA_SIZE  520
#define BOARD_ORIGIN_X   50
#define BOARD_ORIGIN_Y   50
#define PANEL_X          600
#define PANEL_W          290

#define EDGE_THICKNESS   10
#define EDGE_HIT_HALF    14
#define DOT_RADIUS       9

struct GuiContext {
    SDL_Window   *window;
    SDL_Renderer *renderer;
    TTF_Font     *font_title;
    TTF_Font     *font_body;
    TTF_Font     *font_small;

    /* Survol d'une arete */
    bool hover_active;
    char hover_orient;
    int  hover_row;
    int  hover_col;

    /* Zones cliquables des boutons de fin de partie */
    SDL_Rect btn_rematch;
    SDL_Rect btn_quit;
};

static const SDL_Color COL_BG        = { 15,  23,  42, 255 };
static const SDL_Color COL_PANEL     = { 30,  41,  59, 255 };
static const SDL_Color COL_BORDER    = { 51,  65,  85, 255 };
static const SDL_Color COL_TEXT      = { 241, 245, 249, 255 };
static const SDL_Color COL_MUTED     = { 148, 163, 184, 255 };
static const SDL_Color COL_DOT       = { 226, 232, 240, 255 };
static const SDL_Color COL_HOVER     = { 148, 163, 184, 160 };
static const SDL_Color COL_BTN_YES   = { 22,  163, 74,  255 };
static const SDL_Color COL_BTN_NO    = { 220, 38,  38,  255 };

/* J1 Jaune, J2 Rouge, J3 Bleu, J4 Vert, J5 Magenta */
static const SDL_Color PLAYER_COLORS[MAX_PLAYERS] = {
    { 250, 204, 21,  255 },
    { 248, 113, 113, 255 },
    { 96,  165, 250, 255 },
    { 74,  222, 128, 255 },
    { 216, 180, 254, 255 }
};

static const SDL_Color BOX_FILL_COLORS[MAX_PLAYERS] = {
    { 133, 77,  14,  180 },
    { 153, 27,  27,  180 },
    { 30,  64,  175, 180 },
    { 22,  101, 52,  180 },
    { 107, 33,  168, 180 }
};

static const char *FALLBACK_FONTS[] = {
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf",
    "/usr/share/fonts/truetype/freefont/FreeSansBold.ttf",
    NULL
};

static TTF_Font *open_font_with_fallback(const char *path, int size) {
    if (path != NULL) {
        TTF_Font *f = TTF_OpenFont(path, size);
        if (f != NULL) {
            return f;
        }
    }
    for (int i = 0; FALLBACK_FONTS[i] != NULL; i++) {
        TTF_Font *f = TTF_OpenFont(FALLBACK_FONTS[i], size);
        if (f != NULL) {
            return f;
        }
    }
    return NULL;
}

static void draw_filled_circle(SDL_Renderer *r, int cx, int cy, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                SDL_RenderDrawPoint(r, cx + dx, cy + dy);
            }
        }
    }
}

static void draw_text(SDL_Renderer *r, TTF_Font *font, const char *text,
                      int x, int y, SDL_Color color, bool centered) {
    if (!font || !text || text[0] == '\0') {
        return;
    }
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, text, color);
    if (!surf) {
        return;
    }
    SDL_Texture *tex = SDL_CreateTextureFromSurface(r, surf);
    if (tex) {
        SDL_Rect dst = { x, y, surf->w, surf->h };
        if (centered) {
            dst.x -= surf->w / 2;
            dst.y -= surf->h / 2;
        }
        SDL_RenderCopy(r, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

static bool point_in_rect(int x, int y, const SDL_Rect *rc) {
    return x >= rc->x && x <= rc->x + rc->w &&
           y >= rc->y && y <= rc->y + rc->h;
}

static int cell_spacing(int grid_size) {
    return BOARD_AREA_SIZE / (grid_size > 0 ? grid_size : DEFAULT_GRID_SIZE);
}

static bool pick_edge(const GameState *state, int mx, int my,
                      char *orient, int *row, int *col) {
    int n = state->grid_size;
    int step = cell_spacing(n);

    /* Aretes horizontales */
    for (int r = 0; r <= n; r++) {
        int y = BOARD_ORIGIN_Y + r * step;
        for (int c = 0; c < n; c++) {
            int x1 = BOARD_ORIGIN_X + c * step + DOT_RADIUS;
            int x2 = BOARD_ORIGIN_X + (c + 1) * step - DOT_RADIUS;
            if (mx >= x1 && mx <= x2 &&
                my >= y - EDGE_HIT_HALF && my <= y + EDGE_HIT_HALF) {
                *orient = 'H';
                *row = r;
                *col = c;
                return true;
            }
        }
    }

    /* Aretes verticales */
    for (int r = 0; r < n; r++) {
        int y1 = BOARD_ORIGIN_Y + r * step + DOT_RADIUS;
        int y2 = BOARD_ORIGIN_Y + (r + 1) * step - DOT_RADIUS;
        for (int c = 0; c <= n; c++) {
            int x = BOARD_ORIGIN_X + c * step;
            if (mx >= x - EDGE_HIT_HALF && mx <= x + EDGE_HIT_HALF &&
                my >= y1 && my <= y2) {
                *orient = 'V';
                *row = r;
                *col = c;
                return true;
            }
        }
    }

    return false;
}

GuiContext *gui_create(const char *title, const char *font_path) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "Erreur SDL_Init : %s\n", SDL_GetError());
        return NULL;
    }
    if (TTF_Init() != 0) {
        fprintf(stderr, "Erreur TTF_Init : %s\n", TTF_GetError());
        SDL_Quit();
        return NULL;
    }

    GuiContext *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) {
        TTF_Quit();
        SDL_Quit();
        return NULL;
    }

    ctx->window = SDL_CreateWindow(
        title ? title : "Dots and Boxes",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_WIDTH, WIN_HEIGHT, SDL_WINDOW_SHOWN
    );
    if (!ctx->window) {
        fprintf(stderr, "Erreur SDL_CreateWindow : %s\n", SDL_GetError());
        gui_destroy(ctx);
        return NULL;
    }

    ctx->renderer = SDL_CreateRenderer(
        ctx->window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!ctx->renderer) {
        ctx->renderer = SDL_CreateRenderer(ctx->window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ctx->renderer) {
        fprintf(stderr, "Erreur SDL_CreateRenderer : %s\n", SDL_GetError());
        gui_destroy(ctx);
        return NULL;
    }

    SDL_SetRenderDrawBlendMode(ctx->renderer, SDL_BLENDMODE_BLEND);

    ctx->font_title = open_font_with_fallback(font_path, 22);
    ctx->font_body  = open_font_with_fallback(font_path, 16);
    ctx->font_small = open_font_with_fallback(font_path, 13);

    if (!ctx->font_title || !ctx->font_body || !ctx->font_small) {
        fprintf(stderr, "Erreur : aucune police TTF trouvee (%s)\n", TTF_GetError());
        gui_destroy(ctx);
        return NULL;
    }

    ctx->btn_rematch = (SDL_Rect){ PANEL_X + 20,  WIN_HEIGHT - 80, 115, 40 };
    ctx->btn_quit    = (SDL_Rect){ PANEL_X + 155, WIN_HEIGHT - 80, 115, 40 };

    return ctx;
}

void gui_destroy(GuiContext *ctx) {
    if (!ctx) {
        return;
    }
    if (ctx->font_title) TTF_CloseFont(ctx->font_title);
    if (ctx->font_body)  TTF_CloseFont(ctx->font_body);
    if (ctx->font_small) TTF_CloseFont(ctx->font_small);
    if (ctx->renderer)   SDL_DestroyRenderer(ctx->renderer);
    if (ctx->window)     SDL_DestroyWindow(ctx->window);
    free(ctx);
    TTF_Quit();
    SDL_Quit();
}

GuiEvent gui_poll_event(GuiContext *ctx, const GameState *state,
                        int local_id, bool is_spectator) {
    GuiEvent out = { GUI_EVENT_NONE, 0, 0, 0 };
    SDL_Event e;

    bool can_play = state && !is_spectator && !game_is_over(state) &&
                    state->current_turn == local_id;
    bool over = state && game_is_over(state);

    /* Mise a jour du survol */
    ctx->hover_active = false;
    if (can_play) {
        int mx, my;
        SDL_GetMouseState(&mx, &my);
        char o;
        int r, c;
        if (pick_edge(state, mx, my, &o, &r, &c)) {
            int owner = (o == 'H') ? state->h_edges[r][c] : state->v_edges[r][c];
            if (owner == EMPTY_OWNER) {
                ctx->hover_active = true;
                ctx->hover_orient = o;
                ctx->hover_row = r;
                ctx->hover_col = c;
            }
        }
    }

    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            out.type = GUI_EVENT_QUIT;
            return out;
        }
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) {
            out.type = GUI_EVENT_QUIT;
            return out;
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            int mx = e.button.x;
            int my = e.button.y;

            if (over && !is_spectator) {
                if (point_in_rect(mx, my, &ctx->btn_rematch)) {
                    out.type = GUI_EVENT_REMATCH_YES;
                    return out;
                }
                if (point_in_rect(mx, my, &ctx->btn_quit)) {
                    out.type = GUI_EVENT_REMATCH_NO;
                    return out;
                }
            } else if (can_play) {
                char o;
                int r, c;
                if (pick_edge(state, mx, my, &o, &r, &c)) {
                    int owner = (o == 'H') ? state->h_edges[r][c]
                                           : state->v_edges[r][c];
                    if (owner == EMPTY_OWNER) {
                        out.type = GUI_EVENT_MOVE;
                        out.orient = o;
                        out.row = r;
                        out.col = c;
                        return out;
                    }
                }
            }
        }
    }

    return out;
}

static void render_board(GuiContext *ctx, const GameState *state) {
    SDL_Renderer *ren = ctx->renderer;
    int n = state->grid_size;
    int step = cell_spacing(n);

    /* 1. Indices de lignes et colonnes */
    for (int i = 0; i <= n; i++) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d", i);
        draw_text(ren, ctx->font_small, buf,
                  BOARD_ORIGIN_X + i * step, BOARD_ORIGIN_Y - 26,
                  COL_MUTED, true);
        draw_text(ren, ctx->font_small, buf,
                  BOARD_ORIGIN_X - 26, BOARD_ORIGIN_Y + i * step,
                  COL_MUTED, true);
    }

    /* 2. Interieur des carres fermes */
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            int owner = state->boxes[r][c];
            if (owner != EMPTY_OWNER && owner >= 0 && owner < MAX_PLAYERS) {
                SDL_Color fill = BOX_FILL_COLORS[owner];
                SDL_SetRenderDrawColor(ren, fill.r, fill.g, fill.b, fill.a);
                SDL_Rect box = {
                    BOARD_ORIGIN_X + c * step + EDGE_THICKNESS / 2,
                    BOARD_ORIGIN_Y + r * step + EDGE_THICKNESS / 2,
                    step - EDGE_THICKNESS,
                    step - EDGE_THICKNESS
                };
                SDL_RenderFillRect(ren, &box);

                char label[8];
                snprintf(label, sizeof(label), "J%d", owner + 1);
                draw_text(ren, ctx->font_title, label,
                          BOARD_ORIGIN_X + c * step + step / 2,
                          BOARD_ORIGIN_Y + r * step + step / 2,
                          PLAYER_COLORS[owner], true);
            }
        }
    }

    /* 3. Previsualisation au survol */
    if (ctx->hover_active) {
        SDL_SetRenderDrawColor(ren, COL_HOVER.r, COL_HOVER.g, COL_HOVER.b, COL_HOVER.a);
        SDL_Rect bar;
        if (ctx->hover_orient == 'H') {
            bar = (SDL_Rect){
                BOARD_ORIGIN_X + ctx->hover_col * step,
                BOARD_ORIGIN_Y + ctx->hover_row * step - EDGE_THICKNESS / 2,
                step, EDGE_THICKNESS
            };
        } else {
            bar = (SDL_Rect){
                BOARD_ORIGIN_X + ctx->hover_col * step - EDGE_THICKNESS / 2,
                BOARD_ORIGIN_Y + ctx->hover_row * step,
                EDGE_THICKNESS, step
            };
        }
        SDL_RenderFillRect(ren, &bar);
    }

    /* 4. Aretes horizontales posees */
    for (int r = 0; r <= n; r++) {
        for (int c = 0; c < n; c++) {
            int owner = state->h_edges[r][c];
            if (owner != EMPTY_OWNER && owner >= 0 && owner < MAX_PLAYERS) {
                SDL_Color col = PLAYER_COLORS[owner];
                SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
                SDL_Rect bar = {
                    BOARD_ORIGIN_X + c * step,
                    BOARD_ORIGIN_Y + r * step - EDGE_THICKNESS / 2,
                    step, EDGE_THICKNESS
                };
                SDL_RenderFillRect(ren, &bar);
            }
        }
    }

    /* 5. Aretes verticales posees */
    for (int r = 0; r < n; r++) {
        for (int c = 0; c <= n; c++) {
            int owner = state->v_edges[r][c];
            if (owner != EMPTY_OWNER && owner >= 0 && owner < MAX_PLAYERS) {
                SDL_Color col = PLAYER_COLORS[owner];
                SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
                SDL_Rect bar = {
                    BOARD_ORIGIN_X + c * step - EDGE_THICKNESS / 2,
                    BOARD_ORIGIN_Y + r * step,
                    EDGE_THICKNESS, step
                };
                SDL_RenderFillRect(ren, &bar);
            }
        }
    }

    /* 6. Points */
    SDL_SetRenderDrawColor(ren, COL_DOT.r, COL_DOT.g, COL_DOT.b, COL_DOT.a);
    for (int r = 0; r <= n; r++) {
        for (int c = 0; c <= n; c++) {
            draw_filled_circle(ren, BOARD_ORIGIN_X + c * step,
                               BOARD_ORIGIN_Y + r * step, DOT_RADIUS);
        }
    }
}

static void render_panel(GuiContext *ctx, const GameState *state,
                         int local_id, bool is_spectator,
                         const char *status_msg) {
    SDL_Renderer *ren = ctx->renderer;
    SDL_Rect panel = { PANEL_X, 25, PANEL_W, WIN_HEIGHT - 50 };

    SDL_SetRenderDrawColor(ren, COL_PANEL.r, COL_PANEL.g, COL_PANEL.b, COL_PANEL.a);
    SDL_RenderFillRect(ren, &panel);
    SDL_SetRenderDrawColor(ren, COL_BORDER.r, COL_BORDER.g, COL_BORDER.b, COL_BORDER.a);
    SDL_RenderDrawRect(ren, &panel);

    int x = PANEL_X + 20;
    int y = 45;
    char buf[128];

    draw_text(ren, ctx->font_title, "DOTS & BOXES", x, y, COL_TEXT, false);
    y += 32;

    int total_edges = 2 * state->grid_size * (state->grid_size + 1);
    snprintf(buf, sizeof(buf), "Grille %dx%d  |  Coup #%u/%d",
             state->grid_size, state->grid_size, state->move_seq, total_edges);
    draw_text(ren, ctx->font_small, buf, x, y, COL_MUTED, false);
    y += 32;

    /* Scores */
    draw_text(ren, ctx->font_body, "SCORES", x, y, COL_TEXT, false);
    y += 28;

    for (int i = 0; i < state->num_players; i++) {
        bool is_turn = !game_is_over(state) && i == state->current_turn;
        if (is_turn) {
            SDL_Rect hi = { PANEL_X + 10, y - 4, PANEL_W - 20, 28 };
            SDL_SetRenderDrawColor(ren, 51, 65, 85, 255);
            SDL_RenderFillRect(ren, &hi);
        }

        SDL_Color pcol = PLAYER_COLORS[i];
        SDL_SetRenderDrawColor(ren, pcol.r, pcol.g, pcol.b, 255);
        SDL_Rect swatch = { x, y + 3, 12, 12 };
        SDL_RenderFillRect(ren, &swatch);

        const char *tag = (!is_spectator && i == local_id) ? " (vous)" : "";
        snprintf(buf, sizeof(buf), "J%d %s%s : %d",
                 i + 1, state->players[i].name, tag, state->players[i].score);
        draw_text(ren, ctx->font_small, buf, x + 20, y + 1,
                  is_turn ? pcol : COL_TEXT, false);
        y += 32;
    }

    y += 14;

    /* Spectateurs */
    snprintf(buf, sizeof(buf), "SPECTATEURS (%d/%d)",
             state->num_spectators, MAX_SPECTATORS);
    draw_text(ren, ctx->font_body, buf, x, y, COL_TEXT, false);
    y += 26;

    if (state->num_spectators == 0) {
        draw_text(ren, ctx->font_small, "Aucun", x + 10, y, COL_MUTED, false);
        y += 22;
    } else {
        for (int i = 0; i < state->num_spectators; i++) {
            snprintf(buf, sizeof(buf), "- %s", state->spectators[i].name);
            draw_text(ren, ctx->font_small, buf, x + 10, y, COL_MUTED, false);
            y += 20;
        }
    }

    /* Statut en bas du panneau */
    int status_y = WIN_HEIGHT - 145;
    if (game_is_over(state)) {
        int winners[MAX_PLAYERS];
        int count = game_get_winners(state, winners);

        draw_text(ren, ctx->font_body, "PARTIE TERMINEE", x, status_y, COL_TEXT, false);
        if (count == 1) {
            int wid = winners[0];
            snprintf(buf, sizeof(buf), "Gagnant : J%d (%s) - %d pt(s)",
                     wid + 1, state->players[wid].name, state->players[wid].score);
            draw_text(ren, ctx->font_small, buf, x, status_y + 26,
                      PLAYER_COLORS[wid], false);
        } else if (count > 1) {
            snprintf(buf, sizeof(buf), "Egalite (%d joueurs) - %d pt(s)",
                     count, state->players[winners[0]].score);
            draw_text(ren, ctx->font_small, buf, x, status_y + 26, COL_TEXT, false);
        }

        if (!is_spectator) {
            SDL_SetRenderDrawColor(ren, COL_BTN_YES.r, COL_BTN_YES.g, COL_BTN_YES.b, 255);
            SDL_RenderFillRect(ren, &ctx->btn_rematch);
            draw_text(ren, ctx->font_body, "Rejouer",
                      ctx->btn_rematch.x + ctx->btn_rematch.w / 2,
                      ctx->btn_rematch.y + ctx->btn_rematch.h / 2,
                      COL_TEXT, true);

            SDL_SetRenderDrawColor(ren, COL_BTN_NO.r, COL_BTN_NO.g, COL_BTN_NO.b, 255);
            SDL_RenderFillRect(ren, &ctx->btn_quit);
            draw_text(ren, ctx->font_body, "Quitter",
                      ctx->btn_quit.x + ctx->btn_quit.w / 2,
                      ctx->btn_quit.y + ctx->btn_quit.h / 2,
                      COL_TEXT, true);
        }
    } else if (status_msg && status_msg[0] != '\0') {
        draw_text(ren, ctx->font_small, status_msg, x, status_y + 20, COL_TEXT, false);
    } else if (is_spectator) {
        draw_text(ren, ctx->font_small, "Mode spectateur", x, status_y + 20, COL_MUTED, false);
    } else if (state->current_turn == local_id) {
        draw_text(ren, ctx->font_body, "A vous de jouer !", x, status_y + 20,
                  PLAYER_COLORS[local_id], false);
    } else {
        snprintf(buf, sizeof(buf), "Tour de %s...",
                 state->players[state->current_turn].name);
        draw_text(ren, ctx->font_small, buf, x, status_y + 20, COL_MUTED, false);
    }
}

void gui_render(GuiContext *ctx, const GameState *state,
                int local_id, bool is_spectator, const char *status_msg) {
    if (!ctx || !state) {
        return;
    }
    SDL_SetRenderDrawColor(ctx->renderer, COL_BG.r, COL_BG.g, COL_BG.b, 255);
    SDL_RenderClear(ctx->renderer);

    render_board(ctx, state);
    render_panel(ctx, state, local_id, is_spectator, status_msg);

    SDL_RenderPresent(ctx->renderer);
}
