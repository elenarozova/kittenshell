#include "exec.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "builtins.h"

static int status_to_code(int st) {
  if (WIFEXITED(st))
    return WEXITSTATUS(st);
  if (WIFSIGNALED(st))
    return 128 + WTERMSIG(st);
  return 1;
}

static int exec_error_code(int e) { return (e == ENOENT) ? 127 : 126; }

static void run_child(const plan_command_t *pc) {
  execvp(pc->argv[0], pc->argv);
  int code = exec_error_code(errno);
  fprintf(stderr, "kittenshell: %s: %s\n", pc->argv[0],
          errno == ENOENT ? "у котика нет такой команды" : strerror(errno));
  _exit(code);
}

int exec_pipeline(shell_t *sh, const exec_plan_t *plan) {
  if (plan->n_cmds > 1) {
    fprintf(stderr, "kittenshell: pipes will be implemented at stage 6\n");
    return 1;
  }
  const plan_command_t *pc = &plan->cmds[0];
  for (size_t j = 0; j < pc->n_redirs; j++) {
    if (!pc->redirs[j].target) {
      fprintf(stderr, "kittenshell:котик не понимает куда перенаправлять\n");
      return 1;
    }
  }
  if (!pc->argv[0]){return 0;}
  if (!plan->background && is_builtin(pc->argv[0]))
  return run_builtin(sh, pc->argv);
  fflush(NULL);
  pid_t pid = fork();
  if (pid < 0) {
    fprintf(stderr, "kittenshell: fork: %s\n", strerror(errno));
    return 1;
  }
  if (pid == 0) {
    run_child(pc);
  }
  int st;
  pid_t r;
  for (;;) {
    r = waitpid(pid, &st, 0);
    if (r < 0 && errno == EINTR)
      continue;
    break;
  }
  if (r < 0) {
    fprintf(stderr, "kittenshell: waitpid: %s\n", strerror(errno));
    return 1;
  }
  return status_to_code(st);
}