#include "exec.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "builtins.h"
#include "redirect.h"
#include "utils.h" 

static int status_to_code(int st) {
  if (WIFEXITED(st))
    return WEXITSTATUS(st);
  if (WIFSIGNALED(st))
    return 128 + WTERMSIG(st);
  return 1;
}

static int exec_error_code(int e) { return (e == ENOENT) ? 127 : 126; }

static void run_child(shell_t *sh, const plan_command_t *pc) {
  if (apply_plan_redirs(pc->redirs, pc->n_redirs) < 0) {
    _exit(1);
  }
  if (!pc->argv[0]) {
    _exit(0);
  }

  if (is_builtin(pc->argv[0])) {
    int rc = run_builtin(sh, pc->argv);
    fflush(NULL);
    _exit(rc);
  }
  execvp(pc->argv[0], pc->argv);
  int code = exec_error_code(errno);
  fprintf(stderr, "kittenshell: %s: %s\n", pc->argv[0],
          errno == ENOENT ? "у котика нет такой команды" : strerror(errno));
  _exit(code);
}

static void abort_pipeline(pid_t *pids, size_t n) {
  for (size_t i = 0; i < n; i++)
    kill(pids[i], SIGKILL);
  for (size_t i = 0; i < n; i++)
    while (waitpid(pids[i], NULL, 0) < 0 && errno == EINTR)
      ;
}

static int wait_pipeline(const pid_t *pids, size_t n) {
  int result = 1;
  for (size_t i = 0; i < n; i++) {
    int st;
    pid_t r;
    for (;;) {
      r = waitpid(pids[i], &st, WUNTRACED);
      if (r < 0 && errno == EINTR)
        continue;
      if (r > 0 && WIFSTOPPED(st)) {
        kill(pids[i], SIGCONT);
        continue;
      }
      break;
    }
    if (r < 0) {
      fprintf(stderr, "kittenshell: waitpid: %s\n", strerror(errno));
      continue;
    }
    if (i == n - 1) {
      if (WIFEXITED(st))
        result = WEXITSTATUS(st);
      else if (WIFSIGNALED(st))
        result = 128 + WTERMSIG(st);
    }
  }
  return result;
}

static int exec_multi(shell_t *sh, const exec_plan_t *plan) {
  size_t n = plan->n_cmds;
  pid_t *pids = xmalloc(n * sizeof *pids);
  size_t count = 0;
  int prev_read = -1;
  int failed = 0;
  fflush(NULL);
  for (size_t i = 0; i < n; i++) {
    const plan_command_t *pc = &plan->cmds[i];
    int fd[2] = {-1, -1};
    int has_next = (i + 1 < n);
    if (has_next && pipe(fd) < 0) {
      fprintf(stderr, "kittenshell: pipe: %s\n", strerror(errno));
      failed = 1;
      break;
    }
    pid_t pid = fork();
    if (pid < 0) {
      fprintf(stderr, "kittenshell: fork: %s\n", strerror(errno));
      if (has_next) {
        close(fd[0]);
        close(fd[1]);
      }
      failed = 1;
      break;
    }
    if (pid == 0) {
      if (prev_read != -1) {
        dup2(prev_read, 0);
        close(prev_read);
      }
      if (has_next) {
        close(fd[0]);
        dup2(fd[1], 1);
        close(fd[1]);
      }
      run_child(sh, pc);
    }
    pids[count++] = pid;
    if (prev_read != -1) {
      close(prev_read);
    }
    if (has_next) {
      close(fd[1]);
    }
    prev_read = fd[0];
  }
  if (prev_read != -1) {
    close(prev_read);
  }
  if (failed) {
    abort_pipeline(pids, count);
    free(pids);
    return 1;
  }
  int status = wait_pipeline(pids, count);
  free(pids);
  return status;
}

int exec_pipeline(shell_t *sh, const exec_plan_t *plan) {
  if (plan->n_cmds > 1) {
    return exec_multi(sh, plan);
  }
  const plan_command_t *pc = &plan->cmds[0];
  if (!plan->background && (is_builtin(pc->argv[0]) || !pc->argv[0])) {
    if (!pc->argv[0] && pc->n_redirs == 0) {
      return 0;
    }
    if (pc->n_redirs == 0) {
      return run_builtin(sh, pc->argv);
    }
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
    run_child(sh, pc);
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