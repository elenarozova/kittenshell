#include "input.h"
#include "signals.h"
#include "utils.h"
#include "shell.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h> 
#include <poll.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <string.h>
#include <unistd.h>

static char *g_line;
static int g_done;

static void on_line(char *line) {
  rl_callback_handler_remove();
  g_line = line;
  g_done = 1;
}

int input_init(shell_t *sh) {
  (void)sh;
  rl_catch_signals = 0;
  rl_variable_bind("enable-bracketed-paste", "off");
  return signals_init_selfpipe();
}

char *input_read_line(const char *prompt, int *interrupted) {
  struct pollfd p[2];
  p[0].fd = STDIN_FILENO;
  p[0].events = POLLIN;
  p[0].revents = 0;
  p[1].fd = signals_pipe_read_fd();
  p[1].events = POLLIN;
  p[1].revents = 0;

  *interrupted = 0;
  g_done = 0;
  g_line = NULL;

  signals_drain();
  rl_callback_handler_install(prompt, on_line);

  while (!g_done) {
    if (poll(p, 2, -1) < 0) {
      if (errno == EINTR) {
        continue;
      }
      fprintf(stderr, "kittenshell: poll: %s\n", strerror(errno));
      rl_callback_handler_remove();
      return NULL;
    }

    if (p[1].revents & POLLIN) {
      signals_drain();
      rl_callback_sigcleanup();
      rl_replace_line("", 0);
      rl_callback_handler_remove();
      rl_crlf(); /* перевод строки */
      *interrupted = 1;
      rl_callback_handler_install(prompt, on_line);
      continue;
    }

    if (p[0].revents & (POLLIN | POLLHUP))
      rl_callback_read_char();
  }
  return g_line;
}

int history_load(shell_t *sh) {
  using_history();
  const char *home = getenv("HOME");
  if (!home || !*home) {
    sh->history_path = NULL;
    return 0;
  }
  const char *name = "/.kittenshell_history";
  size_t n = strlen(home) + strlen(name) + 1;
  sh->history_path = xmalloc(n);
  snprintf(sh->history_path, n, "%s%s", home, name);
  read_history(sh->history_path);
  return 0;
}

void history_add(const char *line) {
  if (line && *line)
    add_history(line);
}

void history_save(shell_t *sh) {
  if (sh->history_path)
    write_history(sh->history_path);
}