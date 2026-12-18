#include "exec.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "builtins.h"
#include "jobs.h"
#include "redirect.h"
#include "signals.h"
#include "utils.h"

static int status_to_code(int st) {
  if (WIFEXITED(st))
    return WEXITSTATUS(st);
  if (WIFSIGNALED(st))
    return 128 + WTERMSIG(st);
  return 1;
}


static int exec_error_code(int e) { return (e == ENOENT) ? 127 : 126; }

static char *plan_to_string(const exec_plan_t *plan) {
  size_t cap = 64, len = 0;
  char *s = xmalloc(cap);
  s[0] = '\0';
  for (size_t i = 0; i < plan->n_cmds; i++) {
    if (i) {
      const char *sep = " | ";
      while (len + 4 >= cap) {
        cap *= 2;
        s = xrealloc(s, cap);
      }
      strcat(s + len, sep);
      len += 3;
    }
    for (size_t k = 0; plan->cmds[i].argv[k]; k++) {
      const char *w = plan->cmds[i].argv[k];
      size_t wl = strlen(w);
      while (len + wl + 2 >= cap) {
        cap *= 2;
        s = xrealloc(s, cap);
      }
      if (k) {
        s[len++] = ' ';
      }
      memcpy(s + len, w, wl);
      len += wl;
      s[len] = '\0';
    }
  }
  return s;
}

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

static void child_setup(shell_t *sh, const exec_plan_t *plan, size_t idx,
                        pid_t leader, const plan_command_t *pc) {
  if (sh->interactive) {
    pid_t pgid = (idx == 0) ? getpid() : leader;
    if (setpgid(0, pgid) < 0)
      fprintf(stderr, "kittenshell: setpgid: %s\n", strerror(errno));
    if (!plan->background && tcsetpgrp(sh->terminal_fd, pgid) < 0)
      fprintf(stderr, "kittenshell: tcsetpgrp: %s\n", strerror(errno));
    child_signals_foreground();
    return;
  }
  if (plan->background) {
    child_signals_background();
    if (idx == 0) {
      int has_in = 0;
      for (size_t j = 0; j < pc->n_redirs; j++)
        if (pc->redirs[j].type == R_IN)
          has_in = 1;
      if (!has_in) {
        int fd = open("/dev/null", O_RDONLY);
        if (fd >= 0) {
          dup2(fd, STDIN_FILENO);
          if (fd != STDIN_FILENO)
            close(fd);
        }
      }
    }
  }
}

static void parent_group(shell_t *sh, pid_t pid, pid_t leader) {
  if (!sh->interactive)
    return;
  if (setpgid(pid, leader) < 0 && errno != EACCES && errno != ESRCH)
    fprintf(stderr, "kittenshell: setpgid: %s\n", strerror(errno));
}

static void give_terminal(shell_t *sh, const exec_plan_t *plan, pid_t pgid) {
  if (sh->interactive && !plan->background &&
      tcsetpgrp(sh->terminal_fd, pgid) < 0)
    fprintf(stderr, "kittenshell: tcsetpgrp: %s\n", strerror(errno));
}

static void take_terminal(shell_t *sh, const exec_plan_t *plan) {
  if (sh->interactive && !plan->background &&
      tcsetpgrp(sh->terminal_fd, sh->shell_pgid) < 0)
    fprintf(stderr, "kittenshell: tcsetpgrp: %s\n", strerror(errno));
}

static int exec_multi(shell_t *sh, const exec_plan_t *plan) {
  size_t n = plan->n_cmds;
  pid_t *pids = xmalloc(n * sizeof *pids);
  size_t count = 0;
  int prev_read = -1;
  int failed = 0;
  pid_t leader = 0;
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
      child_setup(sh, plan, i, leader, pc);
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
    if (i == 0) {
      leader = pid;
    }
    parent_group(sh, pid, leader);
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
    take_terminal(sh, plan);
    free(pids);
    return 1;
  }
  if (plan->background) {
    char *cmd = plan_to_string(plan);
    jobs_add(sh, pids, count, cmd);
    free(cmd);
    free(pids);
    return 0;
  }
  give_terminal(sh, plan, leader);
  int status = wait_pipeline(pids, count);
  take_terminal(sh, plan);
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
    child_setup(sh, plan, 0, 0, pc);
    run_child(sh, pc);
  }
  parent_group(sh, pid, pid);
  if (plan->background) {
    char *cmd = plan_to_string(plan);
    jobs_add(sh, &pid, 1, cmd);
    free(cmd);
    return 0;
  }
  give_terminal(sh, plan, pid);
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
    take_terminal(sh, plan); 
    return 1;
  }
  take_terminal(sh, plan);
  return status_to_code(st);
}
