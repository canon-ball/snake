#define _POSIX_C_SOURCE 200809L

#include "game.h"
#include "terminal.h"

#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static volatile sig_atomic_t g_stop_requested = 0;

static void handle_stop_signal(int signal_number)
{
    (void) signal_number;
    g_stop_requested = 1;
}

static int64_t monotonic_time_ms(void)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t) now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void sleep_for_ms(long milliseconds)
{
    struct timespec delay;

    delay.tv_sec = milliseconds / 1000;
    delay.tv_nsec = (milliseconds % 1000) * 1000000L;
    nanosleep(&delay, NULL);
}

static bool install_signal_handlers(void)
{
    struct sigaction action;

    action.sa_handler = handle_stop_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    return sigaction(SIGINT, &action, NULL) == 0
        && sigaction(SIGTERM, &action, NULL) == 0;
}

static int print_terminal_requirements_error(void)
{
    fprintf(
        stderr,
        "Snake requires an interactive ANSI terminal of at least %dx%d.\n",
        GAME_MIN_TERMINAL_COLS,
        GAME_MIN_TERMINAL_ROWS
    );
    return 1;
}

int main(void)
{
    GameConfig config = game_default_config();
    GameState state;
    bool running = true;
    bool first_frame = true;
    int64_t next_tick = 0;

    srand((unsigned int) time(NULL));

    game_init(&state, &config);
    (void) game_load_highscore(&state);

    if (!terminal_check_size(GAME_MIN_TERMINAL_COLS, GAME_MIN_TERMINAL_ROWS, NULL, NULL)) {
        return print_terminal_requirements_error();
    }

    if (!install_signal_handlers()) {
        fprintf(stderr, "Failed to install signal handlers.\n");
        return 1;
    }

    if (!terminal_init()) {
        fprintf(stderr, "Failed to initialize terminal controls.\n");
        return 1;
    }

    atexit(terminal_restore);
    next_tick = monotonic_time_ms() + state.tick_ms;

    while (running && !g_stop_requested) {
        TerminalKey key = TERM_KEY_NONE;
        bool redraw = first_frame;

        while ((key = terminal_read_key()) != TERM_KEY_NONE) {
            switch (key) {
            case TERM_KEY_UP:
                redraw = game_set_direction(&state, DIR_UP) || redraw;
                break;
            case TERM_KEY_DOWN:
                redraw = game_set_direction(&state, DIR_DOWN) || redraw;
                break;
            case TERM_KEY_LEFT:
                redraw = game_set_direction(&state, DIR_LEFT) || redraw;
                break;
            case TERM_KEY_RIGHT:
                redraw = game_set_direction(&state, DIR_RIGHT) || redraw;
                break;
            case TERM_KEY_PAUSE:
                game_toggle_pause(&state);
                next_tick = monotonic_time_ms() + state.tick_ms;
                redraw = true;
                break;
            case TERM_KEY_RESTART:
                if (!state.game_over) {
                    break;
                }
                if (!terminal_check_size(GAME_MIN_TERMINAL_COLS, GAME_MIN_TERMINAL_ROWS, NULL, NULL)) {
                    terminal_restore();
                    return print_terminal_requirements_error();
                }
                game_reset(&state, &config);
                next_tick = monotonic_time_ms() + state.tick_ms;
                redraw = true;
                break;
            case TERM_KEY_QUIT:
                running = false;
                break;
            case TERM_KEY_NONE:
                break;
            }
        }

        if (!state.paused && !state.game_over && monotonic_time_ms() >= next_tick) {
            (void) game_step(&state, &config);
            next_tick = monotonic_time_ms() + state.tick_ms;
            redraw = true;

            if (state.game_over) {
                (void) game_save_highscore(&state);
            }
        }

        if (redraw) {
            terminal_draw(&state, &config);
            first_frame = false;
        }

        sleep_for_ms(10);
    }

    (void) game_save_highscore(&state);
    return 0;
}

