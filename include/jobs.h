#ifndef JOBS_H
#define JOBS_H
#include "shell.h"
#include <sys/types.h>

typedef struct job {
    int    id;
    pid_t *pids;
    size_t n;
    size_t done;
    char  *cmd;
    int    notified;
    struct job *next;
} job_t;

int  jobs_add(shell_t *sh, const pid_t *pids, size_t n, const char *cmd);
void jobs_free(shell_t *sh);
void jobs_reap(shell_t *sh);
#endif