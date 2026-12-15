#include "exec.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "builtins.h"
#include "redirect.h"

static int status_to_code(int st) {
  if (WIFEXITED(st))
    return WEXITSTATUS(st);
  if (WIFSIGNALED(st))
    return 128 + WTERMSIG(st);
  return 1;
}

static int exec_error_code(int e) { return (e == ENOENT) ? 127 : 126; }

static void run_child(const plan_command_t *pc) {
  if (apply_plan_redirs(pc->redirs, pc->n_redirs) < 0) {
    _exit(1);
  }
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
  if (!plan->background && (is_builtin(pc->argv[0]) || !pc->argv[0])) {
    if (!pc->argv[0] && pc->n_redirs == 0){return 0;}
    if (pc->n_redirs == 0){return run_builtin(sh, pc->argv);}
    int saved_in = save_fd(STDIN_FILENO);
    int saved_out = save_fd(STDOUT_FILENO);
    if (saved_in < 0 || saved_out < 0) {
      close(saved_in);
      close(saved_out);
      return 1;
    }
    int rc;
    if (apply_plan_redirs(pc->redirs, pc->n_redirs) < 0)
      rc = 1;
    else if (pc->argv[0])
      rc = run_builtin(sh, pc->argv);
    else
      rc = 0;
    fflush(stdout);
    restore_fd(saved_out, STDOUT_FILENO);
    restore_fd(saved_in, STDIN_FILENO);
    return rc;
  }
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