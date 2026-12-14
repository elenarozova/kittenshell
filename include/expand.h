#ifndef EXPAND_H
#define EXPAND_H

#include "parser.h"
#include "shell.h"

typedef struct {
  redir_type_t type;
  char *target;
} plan_redir_t;

typedef struct {
  char **argv;
  plan_redir_t *redirs;
  size_t n_redirs;
} plan_command_t;

typedef struct {
  plan_command_t *cmds;
  size_t n_cmds;
  int background;
} exec_plan_t;

int expand_pipeline(shell_t *sh, const pipeline_t *pl, exec_plan_t *plan);
void exec_plan_free(exec_plan_t *plan);
void exec_plan_dump(const exec_plan_t *plan);

#endif