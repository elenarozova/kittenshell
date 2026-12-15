#ifndef EXEC_H
#define EXEC_H

#include "expand.h"
#include "shell.h"

int exec_pipeline(shell_t *sh, const exec_plan_t *plan);

#endif