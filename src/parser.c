#include "parser.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct {
  token_t *tokens;
  size_t pos;
} parser_t;

static token_t *peek(parser_t *p) { return &p->tokens[p->pos]; }

static token_type_t type(parser_t *p) { return peek(p)->type; }

static int fail(parser_t *p, parse_error_t *err, const char *msg) {
  err->position = peek(p)->position;
  err->message = msg;
  return -1;
}

static void advance(parser_t *p) {
  if (p->tokens[p->pos].type != TOK_EOF) {
    p->pos++;
  }
}

static void word_list_free(word_t *w) {
  while (w) {
    word_t *next = w->next;
    word_free(w);
    w = next;
  }
}

static void redir_free(redir_t *r) {
  while (r) {
    redir_t *next = r->next;
    word_free(r->target);
    free(r);
    r = next;
  }
}

static void command_free(command_t *c) {
  while (c) {
    command_t *next = c->next;
    word_list_free(c->words);
    redir_free(c->redirs);
    free(c);
    c = next;
  }
}

void pipeline_free(pipeline_t *p) {
  while (p) {
    pipeline_t *next = p->next;
    command_free(p->commands);
    free(p);
    p = next;
  }
}

static word_t *take_word(parser_t *p) {
  token_t *t = peek(p);
  word_t *w = t->word;
  t->word = NULL;
  w->next = NULL;
  advance(p);
  return w;
}

static command_t *parse_command(parser_t *p, parse_error_t *err) {
  command_t *cmd = xmalloc(sizeof *cmd);
  cmd->words = NULL;
  cmd->redirs = NULL;
  cmd->next = NULL;
  word_t **wtail = &cmd->words;
  redir_t **rtail = &cmd->redirs;
  for (;;) {
    token_type_t t = type(p);
    if (t == TOK_WORD) {
      *wtail = take_word(p);
      wtail = &(*wtail)->next;
    } else if (t == TOK_LT || t == TOK_GT || t == TOK_DGT) {
      redir_type_t rt = (t == TOK_LT) ? R_IN : (t == TOK_GT) ? R_OUT : R_APPEND;
      advance(p);
      if (type(p) != TOK_WORD) {
        fail(p, err, "Вы не даль адрес перенапревления котику");
        command_free(cmd);
        return NULL;
      }
      redir_t *r = xmalloc(sizeof *r);
      r->type = rt;
      r->target = take_word(p);
      r->next = NULL;
      *rtail = r;
      rtail = &r->next;
    } else {
      break;
    }
  }
  if (!cmd->words && !cmd->redirs) {
    fail(p, err, "Ожидалась команда");
    free(cmd);
    return NULL;
  }
  return cmd;
}

static pipeline_t *parse_pipeline(parser_t *p, parse_error_t *err) {
  command_t *first = parse_command(p, err);
  if (!first) {
    return NULL;
  }
  pipeline_t *pl = xmalloc(sizeof *pl);
  pl->commands = first;
  pl->background = 0;
  pl->next = NULL;
  command_t **tail = &pl->commands;
  while (*tail) {
    tail = &(*tail)->next;
  }
  while (type(p) == TOK_PIPE) {
    advance(p);
    command_t *c = parse_command(p, err);
    if (!c) {
      pipeline_free(pl);
      return NULL;
    }
    *tail = c;
    tail = &c->next;
  }
  return pl;
}

static pipeline_t *parse_list(parser_t *p, parse_error_t *err) {
  if (type(p) == TOK_EOF) {
    return NULL;
  }
  pipeline_t *head = parse_pipeline(p, err);
  if (!head) {
    return NULL;
  }
  pipeline_t *last = head;
  for (;;) {
    token_type_t t = type(p);
    if (t != TOK_SEMI && t != TOK_AMP) {
      break;
    }
    if (t == TOK_AMP) {
      last->background = 1;
    }
    advance(p);
    if (type(p) == TOK_EOF) {
      break;
    }
    pipeline_t *next = parse_pipeline(p, err);
    if (!next) {
      pipeline_free(head);
      return NULL;
    }
    last->next = next;
    last = next;
  }
  return head;
}

int parse_line(token_t *tokens, pipeline_t **out, parse_error_t *err) {
  parser_t p = {tokens, 0};
  err->message = NULL;
  *out = NULL;
  pipeline_t *head = parse_list(&p, err);
  if (err->message) {
    pipeline_free(head);
    return -1;
  }
  if (type(&p) != TOK_EOF) {
    fail(&p, err, "котя не ожидал этого токена");
    pipeline_free(head);
    return -1;
  }
  *out = head;
  return 0;
}

void pipeline_dump(const pipeline_t *p) {
  int i = 1;
  for (; p; p = p->next, i++) {
    printf("pipeline %d%s\n", i, p->background ? " [background]" : "");
    int j = 1;
    for (command_t *c = p->commands; c; c = c->next, j++) {
      printf("  command %d\n    words:", j);
      for (word_t *w = c->words; w; w = w->next) {
        printf(" [");
        for (segment_t *s = w->segments; s; s = s->next)
          printf("%s", s->text);
        printf("]");
        if (w->quoted_or_escaped)
          printf("(qe)");
      }
      printf("\n");
      if (c->redirs) {
        printf("    redirs:");
        for (redir_t *r = c->redirs; r; r = r->next) {
          const char *op = (r->type == R_IN)    ? "<"
                           : (r->type == R_OUT) ? ">"
                                                : ">>";
          printf(" %s ", op);
          for (segment_t *s = r->target->segments; s; s = s->next)
            printf("%s", s->text);
        }
        printf("\n");
      }
    }
  }
}