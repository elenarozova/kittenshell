#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "exec.h"
#include "expand.h"
#include "jobs.h"
#include "lexer.h"
#include "parser.h"
#include "shell.h"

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

int main(int argc, char **argv) {
  shell_t sh = {0};
  sh.next_job_id = 1;
  sh.interactive = isatty(STDIN_FILENO);
  if (argc == 3 && strcmp(argv[1], "-c") == 0) {
      sh.interactive = 0;
      run_line(&sh, argv[2]);
      jobs_reap(&sh);
      jobs_free(&sh);
      return sh.last_status;
  }
  while (!sh.should_exit) {
    jobs_reap(&sh);
    if (sh.interactive) {
      printf("kittenshell$ ");
      fflush(stdout);
    }
    char *line = NULL;
    size_t cap = 0;
    ssize_t len = getline(&line, &cap, stdin);
    if (len < 0) {
      free(line);
      sh.exit_status = sh.last_status;
      break;
    }
    if (len > 0 && line[len - 1] == '\n')
      line[len - 1] = '\0';
    run_line(&sh, line);
    free(line);
  }
  jobs_reap(&sh);
  jobs_free(&sh);
  return sh.exit_status;
}