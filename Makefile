CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -pedantic -O2
CPPFLAGS ?=
LDFLAGS ?=

BIN := snake
SRC := src/main.c src/game.c src/terminal.c
OBJ := $(SRC:.c=.o)
TEST_BIN := tests/test_game
TEST_SRC := tests/test_game.c src/game.c

.PHONY: all run test clean

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $(OBJ)

src/%.o: src/%.c src/game.h src/terminal.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -c $< -o $@

$(TEST_BIN): $(TEST_SRC) src/game.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -o $@ $(TEST_SRC)

run: $(BIN)
	./$(BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(BIN) $(OBJ) $(TEST_BIN)

