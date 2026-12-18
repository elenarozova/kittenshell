#ifndef INPUT_H
#define INPUT_H

#include "shell.h"

int input_init(shell_t *sh);

char *input_read_line(const char *prompt, int *interrupted);

int  history_load(shell_t *sh);
void history_add(const char *line);
void history_save(shell_t *sh);

#endif