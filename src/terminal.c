#define _POSIX_C_SOURCE 200809L

#include "terminal.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

static struct termios g_original_termios;
static int g_original_flags = -1;
static bool g_terminal_active = false;
static int g_escape_state = 0;

static TerminalKey translate_regular_key(char input)
{
    switch (input) {
    case 'w':
    case 'W':
        return TERM_KEY_UP;
    case 's':
    case 'S':
        return TERM_KEY_DOWN;
    case 'a':
    case 'A':
        return TERM_KEY_LEFT;
    case 'd':
    case 'D':
        return TERM_KEY_RIGHT;
    case 'p':
    case 'P':
        return TERM_KEY_PAUSE;
    case 'q':
    case 'Q':
    case 3:
        return TERM_KEY_QUIT;
    case 'r':
    case 'R':
        return TERM_KEY_RESTART;
    default:
        return TERM_KEY_NONE;
    }
}

static size_t append_format(char *buffer, size_t size, size_t used, const char *format, ...)
{
    va_list args;
    int written = 0;

    if (used >= size) {
        return used;
    }

    va_start(args, format);
    written = vsnprintf(buffer + used, size - used, format, args);
    va_end(args);

    if (written < 0) {
        return used;
    }

    if ((size_t) written >= size - used) {
        return size - 1;
    }

    return used + (size_t) written;
}

static void write_buffer(const char *buffer, size_t length)
{
    size_t written = 0;

    while (written < length) {
        ssize_t result = write(STDOUT_FILENO, buffer + written, length - written);

        if (result <= 0) {
            return;
        }

        written += (size_t) result;
    }
}

static const char *status_line(const GameState *state)
{
    if (state->won) {
        return "Board cleared. R restart, Q quit";
    }

    if (state->game_over) {
        return "Game over. R restart, Q quit";
    }

    if (state->paused) {
        return "Paused. P resume, Q quit";
    }

    return "Arrows/WASD move. P pause, Q quit";
}

bool terminal_check_size(int min_cols, int min_rows, int *out_cols, int *out_rows)
{
    struct winsize size;

    if (out_cols != NULL) {
        *out_cols = 0;
    }
    if (out_rows != NULL) {
        *out_rows = 0;
    }

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return false;
    }

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) != 0) {
        return false;
    }

    if (out_cols != NULL) {
        *out_cols = size.ws_col;
    }
    if (out_rows != NULL) {
        *out_rows = size.ws_row;
    }

    return size.ws_col >= min_cols && size.ws_row >= min_rows;
}

bool terminal_init(void)
{
    struct termios raw;
    const char *enter_screen = "\033[?1049h\033[2J\033[H\033[?25l";

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return false;
    }

    if (tcgetattr(STDIN_FILENO, &g_original_termios) != 0) {
        return false;
    }

    g_original_flags = fcntl(STDIN_FILENO, F_GETFL);
    if (g_original_flags < 0) {
        return false;
    }

    raw = g_original_termios;
    raw.c_iflag &= (tcflag_t) ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_cflag |= (tcflag_t) CS8;
    raw.c_lflag &= (tcflag_t) ~(ECHO | ICANON | IEXTEN);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        return false;
    }

    if (fcntl(STDIN_FILENO, F_SETFL, g_original_flags | O_NONBLOCK) != 0) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_original_termios);
        return false;
    }

    write_buffer(enter_screen, strlen(enter_screen));
    g_escape_state = 0;
    g_terminal_active = true;
    return true;
}

void terminal_restore(void)
{
    const char *leave_screen = "\033[?25h\033[0m\033[?1049l";

    if (!g_terminal_active) {
        return;
    }

    if (g_original_flags >= 0) {
        (void) fcntl(STDIN_FILENO, F_SETFL, g_original_flags);
    }

    (void) tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_original_termios);
    write_buffer(leave_screen, strlen(leave_screen));
    g_terminal_active = false;
}

TerminalKey terminal_read_key(void)
{
    unsigned char input = 0;
    ssize_t bytes_read = read(STDIN_FILENO, &input, sizeof(input));

    if (bytes_read <= 0) {
        return TERM_KEY_NONE;
    }

    if (g_escape_state == 1) {
        if (input == '[') {
            g_escape_state = 2;
            return TERM_KEY_NONE;
        }

        g_escape_state = 0;
        return translate_regular_key((char) input);
    }

    if (g_escape_state == 2) {
        g_escape_state = 0;
        switch (input) {
        case 'A':
            return TERM_KEY_UP;
        case 'B':
            return TERM_KEY_DOWN;
        case 'C':
            return TERM_KEY_RIGHT;
        case 'D':
            return TERM_KEY_LEFT;
        default:
            return TERM_KEY_NONE;
        }
    }

    if (input == '\033') {
        g_escape_state = 1;
        return TERM_KEY_NONE;
    }

    return translate_regular_key((char) input);
}

void terminal_draw(const GameState *state, const GameConfig *config)
{
    char buffer[16384];
    size_t used = 0;

    used = append_format(buffer, sizeof(buffer), used, "\033[H\033[2J");
    used = append_format(
        buffer,
        sizeof(buffer),
        used,
        "\033[HScore:%4d  Best:%4d  Tick:%3dms\n",
        state->score,
        state->best_score,
        state->tick_ms
    );
    used = append_format(buffer, sizeof(buffer), used, "%s\n", status_line(state));
    used = append_format(buffer, sizeof(buffer), used, "+");
    for (int x = 0; x < config->board_width; ++x) {
        used = append_format(buffer, sizeof(buffer), used, "-");
    }
    used = append_format(buffer, sizeof(buffer), used, "+\n");

    for (int y = 0; y < config->board_height; ++y) {
        used = append_format(buffer, sizeof(buffer), used, "|");
        for (int x = 0; x < config->board_width; ++x) {
            Point cell = { x, y };
            char symbol = ' ';

            if (state->snake_length > 0 && state->snake[0].x == x && state->snake[0].y == y) {
                symbol = '@';
            } else if (state->food.x == x && state->food.y == y) {
                symbol = '*';
            } else if (game_cell_occupied(state, cell)) {
                symbol = 'o';
            }

            used = append_format(buffer, sizeof(buffer), used, "%c", symbol);
        }
        used = append_format(buffer, sizeof(buffer), used, "|\n");
    }

    used = append_format(buffer, sizeof(buffer), used, "+");
    for (int x = 0; x < config->board_width; ++x) {
        used = append_format(buffer, sizeof(buffer), used, "-");
    }
    used = append_format(buffer, sizeof(buffer), used, "+");

    write_buffer(buffer, used);
}
