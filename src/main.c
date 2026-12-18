#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "exec.h"
#include "expand.h"
#include "input.h"
#include "jobs.h"
#include "lexer.h"
#include "parser.h"
#include "shell.h"
#include "signals.h"
#include "utils.h"

static void run_line(shell_t *sh, const char *line) {
  parse_error_t err;
  token_t *toks;
  size_t ntoks;
  if (lex_line(line, &toks, &ntoks, &err) < 0) {
    fprintf(stderr, "kittenshell: %s (position %zu)\n", err.message,
            err.position);
    sh->last_status = 2;
    return;
  }
  pipeline_t *tree;
  if (parse_line(toks, &tree, &err) < 0) {
    fprintf(stderr, "kittenshell: syntax error at %zu: %s\n", err.position,
            err.message);
    sh->last_status = 2;
    tokens_free(toks, ntoks);
    return;
  }
  for (pipeline_t *p = tree; p; p = p->next) {
    exec_plan_t plan;
    expand_pipeline(sh, p, &plan);
    sh->last_status = exec_pipeline(sh, &plan);
    exec_plan_free(&plan);
    if (sh->should_exit) {
      break;
    }
  }

  pipeline_free(tree);
  tokens_free(toks, ntoks);
}

static char *make_prompt(void) {
  char *cwd = xgetcwd();
  const char *dir = cwd ? cwd : "?";
  size_t n = strlen("kittenshell:") + strlen(dir) + strlen("$ ") + 1;
  char *p = xmalloc(n);
  snprintf(p, n, "kittenshell:%s$ ", dir);
  free(cwd);
  return p;
}

static char *read_line_raw(void) {
  size_t cap = 64, len = 0;
  char *buf = xmalloc(cap);
  for (;;) {
    char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      free(buf);
      return NULL;
    }
    if (n == 0) {
      if (len == 0) {
        free(buf);
        return NULL;
      }
      break;
    }
    if (c == '\n')
      break;
    if (len + 1 >= cap) {
      cap *= 2;
      buf = xrealloc(buf, cap);
    }
    buf[len++] = c;
  }
  buf[len] = '\0';
  return buf;
}

int main(int argc, char **argv) {
  shell_t sh = {0};
  sh.next_job_id = 1;
  sh.interactive = isatty(STDIN_FILENO);
  sh.terminal_fd = STDIN_FILENO;
  if (argc == 3 && strcmp(argv[1], "-c") == 0) {
    sh.interactive = 0;
    run_line(&sh, argv[2]);
    jobs_reap(&sh);
    jobs_free(&sh);
    return sh.last_status;
  }
  if (shell_init_interactive(&sh) < 0) {
    return 1;
  }
  if (sh.interactive) {
    if (input_init(&sh) < 0)
      return 1;
    history_load(&sh);
  }
  while (!sh.should_exit) {
    jobs_reap(&sh);
    char *line = NULL;
    if (sh.interactive) {
      int interrupted = 0;
      char *prompt = make_prompt();
      line = input_read_line(prompt, &interrupted);
      free(prompt);
      if (interrupted)
        sh.last_status = 130;
      if (!line) {
        sh.exit_status = sh.last_status;
        break;
      }
    } else {
      line = read_line_raw(); /* вместо getline */
      if (!line) {
        sh.exit_status = sh.last_status;
        break;
      }
    }
    if (sh.interactive) {
      history_add(line);
    }
    run_line(&sh, line);
    free(line);
  }
  jobs_reap(&sh);
  jobs_free(&sh);
  if (sh.interactive){history_save(&sh);}
  free(sh.history_path);
  return sh.exit_status;
}
