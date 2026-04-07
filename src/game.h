#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>

#define GAME_MAX_CELLS 2048
#define GAME_BOARD_WIDTH 30
#define GAME_BOARD_HEIGHT 20
#define GAME_MIN_TERMINAL_COLS 40
#define GAME_MIN_TERMINAL_ROWS 24

typedef struct {
    int x;
    int y;
} Point;

typedef enum {
    DIR_UP = 0,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
} Direction;

typedef enum {
    GAME_STEP_OK = 0,
    GAME_STEP_ATE_FOOD,
    GAME_STEP_COLLISION
} GameStepResult;

typedef struct {
    int board_width;
    int board_height;
    int score_per_food;
    int initial_tick_ms;
    int min_tick_ms;
    int tick_step_ms;
} GameConfig;

typedef struct {
    Point snake[GAME_MAX_CELLS];
    size_t snake_length;
    Direction direction;
    Direction pending_direction;
    Point food;
    int score;
    int best_score;
    int tick_ms;
    bool paused;
    bool game_over;
    bool won;
} GameState;

GameConfig game_default_config(void);
void game_init(GameState *state, const GameConfig *config);
void game_reset(GameState *state, const GameConfig *config);
bool game_set_direction(GameState *state, Direction direction);
GameStepResult game_step(GameState *state, const GameConfig *config);
void game_toggle_pause(GameState *state);
bool game_load_highscore(GameState *state);
bool game_save_highscore(const GameState *state);
bool game_cell_occupied(const GameState *state, Point point);

#endif

