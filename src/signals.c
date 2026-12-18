#include "signals.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int sig_pipe[2] = {-1, -1};

static void on_sigint(int sig) {
  int saved = errno;
  unsigned char b = (unsigned char)sig;
  ssize_t n = write(sig_pipe[1], &b, 1);
  (void)n;
  errno = saved;
}

int signals_init_selfpipe(void) {
  if (pipe(sig_pipe) < 0) {
    fprintf(stderr, "kittenshell: pipe: %s\n", strerror(errno));
    return -1;
  }
  for (int i = 0; i < 2; i++) {
    int fl = fcntl(sig_pipe[i], F_GETFL);
    int fd = fcntl(sig_pipe[i], F_GETFD);
    if (fl < 0 || fd < 0 || fcntl(sig_pipe[i], F_SETFL, fl | O_NONBLOCK) < 0 ||
        fcntl(sig_pipe[i], F_SETFD, fd | FD_CLOEXEC) < 0) {
      fprintf(stderr, "kittenshell: fcntl: %s\n", strerror(errno));
      return -1;
    }
  }
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = on_sigint;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;
  if (sigaction(SIGINT, &sa, NULL) < 0) {
    fprintf(stderr, "kittenshell: sigaction: %s\n", strerror(errno));
    return -1;
  }
  return 0;
}

int signals_pipe_read_fd(void) { return sig_pipe[0]; }

void signals_drain(void) {
  char buf[64];
  while (read(sig_pipe[0], buf, sizeof buf) > 0)
    ;
}

static int set_signal(int sig, void (*handler)(int)) {
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = handler;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;
  if (sigaction(sig, &sa, NULL) < 0) {
    fprintf(stderr, "kittenshell: sigaction: %s\n", strerror(errno));
    return -1;
  }
  return 0;
}

int shell_init_interactive(shell_t *sh) {
  if (!sh->interactive)
    return 0;
  pid_t fg;
  while ((fg = tcgetpgrp(STDIN_FILENO)) != getpgrp()) {
    if (fg < 0) {
      fprintf(stderr, "kittenshell: tcgetpgrp: %s\n", strerror(errno));
      return -1;
    }
    if (kill(0, SIGTTIN) < 0) { /* pid 0 = вся наша группа */
      fprintf(stderr, "kittenshell: kill: %s\n", strerror(errno));
      return -1;
    }
  }
  if (set_signal(SIGINT, SIG_IGN) < 0 || set_signal(SIGQUIT, SIG_IGN) < 0 ||
      set_signal(SIGTSTP, SIG_IGN) < 0 || set_signal(SIGTTIN, SIG_IGN) < 0 ||
      set_signal(SIGTTOU, SIG_IGN) < 0 || set_signal(SIGPIPE, SIG_IGN) < 0 ||
      set_signal(SIGCHLD, SIG_DFL) < 0) {
    return -1;
  }
  if (getpgrp() != getpid() && setpgid(0, 0) < 0) {
    fprintf(stderr, "kittenshell: setpgid: %s\n", strerror(errno));
    return -1;
  }
  sh->shell_pgid = getpgrp();
  sh->terminal_fd = STDIN_FILENO;
  if (tcsetpgrp(sh->terminal_fd, sh->shell_pgid) < 0) {
    fprintf(stderr, "kittenshell: tcsetpgrp: %s\n", strerror(errno));
    return -1;
  }
  return 0;
}

void child_signals_foreground(void) {
  set_signal(SIGINT, SIG_DFL);
  set_signal(SIGQUIT, SIG_DFL);
  set_signal(SIGPIPE, SIG_DFL);
  set_signal(SIGTTIN, SIG_DFL);
  set_signal(SIGTTOU, SIG_DFL);
  set_signal(SIGCHLD, SIG_DFL);
}

void child_signals_background(void) {
  set_signal(SIGINT, SIG_IGN);
  set_signal(SIGQUIT, SIG_IGN);
}