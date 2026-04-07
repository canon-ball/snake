# Snake CLI

A small Snake game for Linux terminals written in C.

## Build

```sh
make
```

## Run

```sh
make run
```

You can also start the compiled binary directly:

```sh
./snake
```

## Controls

- Arrow keys or `W/A/S/D`: move
- `P`: pause/resume
- `R`: restart after game over
- `Q`: quit

## Notes

- The game needs an ANSI-capable terminal at least `40x24`.
- Best score is stored in `$XDG_STATE_HOME/snake-cli/highscore` or `$HOME/.local/state/snake-cli/highscore`.

