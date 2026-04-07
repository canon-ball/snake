#define _POSIX_C_SOURCE 200809L

#include "game.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static bool points_equal(Point left, Point right)
{
    return left.x == right.x && left.y == right.y;
}

static bool directions_are_opposites(Direction first, Direction second)
{
    return (first == DIR_UP && second == DIR_DOWN)
        || (first == DIR_DOWN && second == DIR_UP)
        || (first == DIR_LEFT && second == DIR_RIGHT)
        || (first == DIR_RIGHT && second == DIR_LEFT);
}

static Point next_head_position(const GameState *state)
{
    Point next = state->snake[0];

    switch (state->direction) {
    case DIR_UP:
        next.y -= 1;
        break;
    case DIR_DOWN:
        next.y += 1;
        break;
    case DIR_LEFT:
        next.x -= 1;
        break;
    case DIR_RIGHT:
        next.x += 1;
        break;
    }

    return next;
}

static bool build_state_dir_path(char *buffer, size_t size)
{
    const char *xdg_state_home = getenv("XDG_STATE_HOME");
    const char *home = getenv("HOME");
    int written = 0;

    if (xdg_state_home != NULL && xdg_state_home[0] != '\0') {
        written = snprintf(buffer, size, "%s/snake-cli", xdg_state_home);
    } else if (home != NULL && home[0] != '\0') {
        written = snprintf(buffer, size, "%s/.local/state/snake-cli", home);
    } else {
        return false;
    }

    return written > 0 && (size_t) written < size;
}

static bool build_highscore_path(char *buffer, size_t size)
{
    char directory[PATH_MAX];
    int written = 0;

    if (!build_state_dir_path(directory, sizeof(directory))) {
        return false;
    }

    written = snprintf(buffer, size, "%s/highscore", directory);
    return written > 0 && (size_t) written < size;
}

static bool ensure_directory_recursive(const char *path)
{
    char buffer[PATH_MAX];
    size_t length = strlen(path);

    if (length == 0 || length >= sizeof(buffer)) {
        return false;
    }

    memcpy(buffer, path, length + 1);

    for (size_t index = 1; index < length; ++index) {
        if (buffer[index] != '/') {
            continue;
        }

        buffer[index] = '\0';
        if (mkdir(buffer, 0700) != 0 && errno != EEXIST) {
            return false;
        }
        buffer[index] = '/';
    }

    if (mkdir(buffer, 0700) != 0 && errno != EEXIST) {
        return false;
    }

    return true;
}

static bool spawn_food(GameState *state, const GameConfig *config)
{
    size_t board_cells = (size_t) config->board_width * (size_t) config->board_height;

    if (state->snake_length >= board_cells) {
        state->food.x = -1;
        state->food.y = -1;
        state->won = true;
        state->game_over = true;
        return false;
    }

    for (size_t attempt = 0; attempt < board_cells * 2; ++attempt) {
        Point candidate;

        candidate.x = rand() % config->board_width;
        candidate.y = rand() % config->board_height;

        if (!game_cell_occupied(state, candidate)) {
            state->food = candidate;
            return true;
        }
    }

    for (int y = 0; y < config->board_height; ++y) {
        for (int x = 0; x < config->board_width; ++x) {
            Point candidate = { x, y };

            if (!game_cell_occupied(state, candidate)) {
                state->food = candidate;
                return true;
            }
        }
    }

    state->food.x = -1;
    state->food.y = -1;
    state->won = true;
    state->game_over = true;
    return false;
}

static void advance_snake(GameState *state, Point new_head, bool grows)
{
    size_t last_index = grows ? state->snake_length : state->snake_length - 1;

    for (size_t index = last_index; index > 0; --index) {
        state->snake[index] = state->snake[index - 1];
    }

    state->snake[0] = new_head;

    if (grows && state->snake_length < GAME_MAX_CELLS) {
        state->snake_length += 1;
    }
}

static void update_best_score(GameState *state)
{
    if (state->score > state->best_score) {
        state->best_score = state->score;
    }
}

GameConfig game_default_config(void)
{
    GameConfig config;

    config.board_width = GAME_BOARD_WIDTH;
    config.board_height = GAME_BOARD_HEIGHT;
    config.score_per_food = 10;
    config.initial_tick_ms = 180;
    config.min_tick_ms = 70;
    config.tick_step_ms = 5;

    return config;
}

void game_init(GameState *state, const GameConfig *config)
{
    memset(state, 0, sizeof(*state));
    game_reset(state, config);
}

void game_reset(GameState *state, const GameConfig *config)
{
    int preserved_best_score = state->best_score;
    int center_x = config->board_width / 2;
    int center_y = config->board_height / 2;

    memset(state, 0, sizeof(*state));
    state->best_score = preserved_best_score;
    state->snake_length = 3;
    state->direction = DIR_RIGHT;
    state->pending_direction = DIR_RIGHT;
    state->tick_ms = config->initial_tick_ms;
    state->snake[0] = (Point) { center_x, center_y };
    state->snake[1] = (Point) { center_x - 1, center_y };
    state->snake[2] = (Point) { center_x - 2, center_y };
    spawn_food(state, config);
}

bool game_set_direction(GameState *state, Direction direction)
{
    if (state->paused || state->game_over) {
        return false;
    }

    if (directions_are_opposites(state->direction, direction)) {
        return false;
    }

    state->pending_direction = direction;
    return true;
}

GameStepResult game_step(GameState *state, const GameConfig *config)
{
    Point next_head;
    bool grows = false;
    size_t collision_limit = 0;

    if (state->paused || state->game_over) {
        return GAME_STEP_OK;
    }

    state->direction = state->pending_direction;
    next_head = next_head_position(state);

    if (next_head.x < 0 || next_head.x >= config->board_width
        || next_head.y < 0 || next_head.y >= config->board_height) {
        state->game_over = true;
        update_best_score(state);
        return GAME_STEP_COLLISION;
    }

    grows = points_equal(next_head, state->food);
    collision_limit = grows ? state->snake_length : state->snake_length - 1;

    for (size_t index = 0; index < collision_limit; ++index) {
        if (points_equal(state->snake[index], next_head)) {
            state->game_over = true;
            update_best_score(state);
            return GAME_STEP_COLLISION;
        }
    }

    advance_snake(state, next_head, grows);

    if (!grows) {
        return GAME_STEP_OK;
    }

    state->score += config->score_per_food;
    if (state->tick_ms > config->min_tick_ms) {
        int reduced_tick = state->tick_ms - config->tick_step_ms;
        state->tick_ms = reduced_tick > config->min_tick_ms
            ? reduced_tick
            : config->min_tick_ms;
    }

    update_best_score(state);
    spawn_food(state, config);
    return GAME_STEP_ATE_FOOD;
}

void game_toggle_pause(GameState *state)
{
    if (state->game_over) {
        return;
    }

    state->paused = !state->paused;
}

bool game_load_highscore(GameState *state)
{
    char path[PATH_MAX];
    FILE *file = NULL;
    int highscore = 0;

    if (!build_highscore_path(path, sizeof(path))) {
        return false;
    }

    file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }

    if (fscanf(file, "%d", &highscore) == 1 && highscore >= 0) {
        if (highscore > state->best_score) {
            state->best_score = highscore;
        }
        fclose(file);
        return true;
    }

    fclose(file);
    return false;
}

bool game_save_highscore(const GameState *state)
{
    char directory[PATH_MAX];
    char path[PATH_MAX];
    FILE *file = NULL;

    if (!build_state_dir_path(directory, sizeof(directory))) {
        return false;
    }

    if (!ensure_directory_recursive(directory)) {
        return false;
    }

    if (!build_highscore_path(path, sizeof(path))) {
        return false;
    }

    file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }

    if (fprintf(file, "%d\n", state->best_score) < 0) {
        fclose(file);
        return false;
    }

    fclose(file);
    return true;
}

bool game_cell_occupied(const GameState *state, Point point)
{
    for (size_t index = 0; index < state->snake_length; ++index) {
        if (points_equal(state->snake[index], point)) {
            return true;
        }
    }

    return false;
}

