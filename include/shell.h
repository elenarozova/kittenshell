#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>
#include <sys/types.h>

struct job;


typedef struct {
  int last_status;
  int interactive;
  int should_exit;
  int exit_status;
  struct job *jobs;
  int next_job_id;
  pid_t shell_pgid;
  int terminal_fd;
  char *history_path;
} shell_t;

#endif