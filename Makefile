CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -Werror -pedantic -g -MMD -MP
CPPFLAGS := -Iinclude -D_XOPEN_SOURCE=700
LDLIBS   := -lreadline

SRC := $(wildcard src/*.c)
OBJ := $(SRC:src/%.c=build/%.o)
BIN := kittenshell

.PHONY: all clean

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

build/%.o: src/%.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build $(BIN)

-include $(OBJ:.o=.d)