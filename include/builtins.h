#ifndef BUILTINS_H
#define BUILTINS_H

#include "shell.h"

typedef int (*builtin_fn)(shell_t *sh, char **argv);

typedef struct {
  const char *name;
  builtin_fn fn;
} builtin_t;

int is_builtin(const char *name);

int run_builtin(shell_t *sh, char **argv);

#endif