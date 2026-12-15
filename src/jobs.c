#include "jobs.h"
#include "utils.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

int jobs_add(shell_t *sh, const pid_t *pids, size_t n, const char *cmd) {
  job_t *j = xmalloc(sizeof *j);
  j->id = sh->next_job_id++;
  j->pids = xmalloc(n * sizeof *j->pids);
  memcpy(j->pids, pids, n * sizeof *pids);
  j->n = n;
  j->done = 0;
  j->cmd = xstrdup(cmd);
  j->notified = 0;
  j->next = sh->jobs;
  sh->jobs = j;
  if (sh->interactive)
    printf("[%d] %d\n", j->id, pids[n - 1]);
  return j->id;
}

void jobs_free(shell_t *sh) {
  job_t *j = sh->jobs;
  while (j) {
    job_t *next = j->next;
    free(j->pids);
    free(j->cmd);
    free(j);
    j = next;
  }
  sh->jobs = NULL;
}

void jobs_reap(shell_t *sh) {
  int st;
  pid_t pid;
  while ((pid = waitpid(-1, &st, WNOHANG | WUNTRACED)) > 0) {
    if (WIFSTOPPED(st)) {
      kill(pid, SIGCONT);
      continue;
    }
    for (job_t *j = sh->jobs; j; j = j->next)
      for (size_t i = 0; i < j->n; i++)
        if (j->pids[i] == pid) {
          j->pids[i] = -1;
          j->done++;
        }
  }
  job_t **pp = &sh->jobs;
  while (*pp) {
    job_t *j = *pp;
    if (j->done == j->n) {
      if (sh->interactive)
        printf("[%d] Done %s\n", j->id, j->cmd);
      *pp = j->next;
      free(j->pids);
      free(j->cmd);
      free(j);
    } else {
      pp = &j->next;
    }
  }
}