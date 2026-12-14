#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "expand.h"
#include "lexer.h"
#include "parser.h"
#include "shell.h"

int main(int argc, char **argv) {
  shell_t sh = {0};
  sh.interactive = isatty(STDIN_FILENO);
  if (argc == 3 && strcmp(argv[1], "-c") == 0) {
    printf("Мурлычу %s\n", argv[2]);
    return 0;
  }
  while (!sh.should_exit) {
    if (sh.interactive) {
      printf("kittenshell$ ");
      fflush(stdout);
    }
    char *line = NULL;
    size_t cap = 0;
    ssize_t len = getline(&line, &cap, stdin);
    if (len == -1) { // Ctrl+D или конец файла
      free(line);
      break;
    }
    if (len > 0 && line[len - 1] == '\n') { // Убираем \n
      line[len - 1] = '\0';
      len--;
    }
    if (len == 0) {
      free(line);
      continue;
    }
    parse_error_t perr;
    token_t *toks;
    size_t ntoks;

    if (lex_line(line, &toks, &ntoks, &perr) < 0) {
      fprintf(stderr, "kittenshell: %s (position %zu)\n", perr.message,
              perr.position);
      sh.last_status = 2; /* FR-3: ошибка разбора = 2 */
    } else {
      pipeline_t *tree;
      if (parse_line(toks, &tree, &perr) < 0) {
        fprintf(stderr, "kittenshell: syntax error at %zu: %s\n", perr.position,
                perr.message);
        sh.last_status = 2;
      } else {
        for (pipeline_t *p = tree; p; p = p->next) {
          exec_plan_t plan;
          expand_pipeline(&sh, p, &plan);
          exec_plan_dump(&plan);
          exec_plan_free(&plan);
        }
        pipeline_free(tree);
      }
      tokens_free(toks, ntoks);
    }
    free(line);
  }
  return sh.exit_status;
}