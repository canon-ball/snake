#include "game.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void test_growth_and_score_increment(void)
{
    GameConfig config = game_default_config();
    GameState state;
    int initial_tick = 0;
    Point food = { 0, 0 };

    srand(1);
    game_init(&state, &config);
    initial_tick = state.tick_ms;
    food.x = state.snake[0].x + 1;
    food.y = state.snake[0].y;
    state.food = food;

    assert(game_step(&state, &config) == GAME_STEP_ATE_FOOD);
    assert(state.snake_length == 4);
    assert(state.score == config.score_per_food);
    assert(state.best_score == config.score_per_food);
    assert(state.tick_ms == initial_tick - config.tick_step_ms);
    assert(state.snake[0].x == food.x);
    assert(state.snake[0].y == food.y);
}

static void test_wall_collision(void)
{
    GameConfig config = game_default_config();
    GameState state;

    srand(2);
    game_init(&state, &config);
    state.snake[0] = (Point) { config.board_width - 1, 5 };
    state.snake[1] = (Point) { config.board_width - 2, 5 };
    state.snake[2] = (Point) { config.board_width - 3, 5 };
    state.direction = DIR_RIGHT;
    state.pending_direction = DIR_RIGHT;

    assert(game_step(&state, &config) == GAME_STEP_COLLISION);
    assert(state.game_over);
}

static void test_self_collision(void)
{
    GameConfig config = game_default_config();
    GameState state;

    srand(3);
    game_init(&state, &config);
    state.snake_length = 5;
    state.snake[0] = (Point) { 5, 5 };
    state.snake[1] = (Point) { 4, 5 };
    state.snake[2] = (Point) { 4, 6 };
    state.snake[3] = (Point) { 5, 6 };
    state.snake[4] = (Point) { 6, 6 };
    state.direction = DIR_DOWN;
    state.pending_direction = DIR_DOWN;

    assert(game_step(&state, &config) == GAME_STEP_COLLISION);
    assert(state.game_over);
}

static void test_reverse_direction_is_rejected(void)
{
    GameConfig config = game_default_config();
    GameState state;

    srand(4);
    game_init(&state, &config);

    assert(game_set_direction(&state, DIR_UP));
    assert(state.pending_direction == DIR_UP);
    assert(!game_set_direction(&state, DIR_LEFT));
    assert(state.pending_direction == DIR_UP);
}

static void test_speed_floor_behavior(void)
{
    GameConfig config = game_default_config();
    GameState state;

    config.board_width = 80;
    config.board_height = 20;

    srand(5);
    game_init(&state, &config);

    for (int index = 0; index < 30; ++index) {
        state.food = (Point) { state.snake[0].x + 1, state.snake[0].y };
        assert(game_step(&state, &config) == GAME_STEP_ATE_FOOD);
        assert(!state.game_over);
    }

    assert(state.tick_ms == config.min_tick_ms);
}

static void test_pause_toggle(void)
{
    GameConfig config = game_default_config();
    GameState state;

    srand(6);
    game_init(&state, &config);

    assert(!state.paused);
    game_toggle_pause(&state);
    assert(state.paused);
    game_toggle_pause(&state);
    assert(!state.paused);
}

int main(void)
{
    test_growth_and_score_increment();
    test_wall_collision();
    test_self_collision();
    test_reverse_direction_is_rejected();
    test_speed_floor_behavior();
    test_pause_toggle();
    printf("All tests passed.\n");
    return 0;
}
