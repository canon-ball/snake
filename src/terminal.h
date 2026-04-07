#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdbool.h>

#include "game.h"

typedef enum {
    TERM_KEY_NONE = 0,
    TERM_KEY_UP,
    TERM_KEY_DOWN,
    TERM_KEY_LEFT,
    TERM_KEY_RIGHT,
    TERM_KEY_PAUSE,
    TERM_KEY_QUIT,
    TERM_KEY_RESTART
} TerminalKey;

bool terminal_check_size(int min_cols, int min_rows, int *out_cols, int *out_rows);
bool terminal_init(void);
void terminal_restore(void);
TerminalKey terminal_read_key(void);
void terminal_draw(const GameState *state, const GameConfig *config);

#endif

