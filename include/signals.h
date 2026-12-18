#ifndef SIGNALS_H
#define SIGNALS_H

#include "shell.h"

int shell_init_interactive(shell_t *sh);

void child_signals_foreground(void);

void child_signals_background(void);

int signals_init_selfpipe(void);

int signals_pipe_read_fd(void);

void signals_drain(void);

#endif