CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -Werror -pedantic -g -MMD -MP
CPPFLAGS := -Iinclude -D_XOPEN_SOURCE=700
LDLIBS   := -lreadline
SRC      := $(wildcard src/*.c)
OBJ      := $(SRC:src/%.c=build/%.o)
BIN      := kittenshell
TESTS    := parser commands redirections pipelines expansion

.PHONY: all clean test valgrind asan

all: $(BIN)                # ← ПЕРВАЯ цель, она же по умолчанию

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

build/%.o: src/%.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build $(BIN)

test: $(BIN)
	for t in $(TESTS); do \
	  timeout 60s sh tests/$$t.sh ./$(BIN) || exit 1; \
	done

valgrind: $(BIN) | build
	rm -f build/valgrind.*.log
	valgrind --leak-check=full --show-leak-kinds=all \
	  --errors-for-leak-kinds=definite,indirect --error-exitcode=99 \
	  --trace-children=no --log-file=build/valgrind.%p.log \
	  --suppressions=tests/valgrind.supp ./$(BIN) < tests/valgrind.msh

-include $(OBJ:.o=.d)
