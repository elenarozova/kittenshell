#ifndef PARSER_H
#define PARSER_H
#include "lexer.h"

typedef enum { R_IN, R_OUT, R_APPEND } redir_type_t;

typedef struct redir {
  redir_type_t type;
  word_t *target;
  struct redir *next;
} redir_t;

typedef struct command {
  word_t *words;
  redir_t *redirs;
  struct command *next;
} command_t;

typedef struct pipeline {
  command_t *commands;
  int background;
  struct pipeline *next;
} pipeline_t;

int parse_line(token_t *tokens, pipeline_t **out, parse_error_t *err);

void pipeline_dump(const pipeline_t *p);

void pipeline_free(pipeline_t *p);

#endif