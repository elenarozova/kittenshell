#include "lexer.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>

typedef enum { NORMAL, SINGLE, DOUBLE } state_t;

typedef struct {
  const char *line;
  size_t i;

  token_t *arr;
  size_t n;
  size_t cap;

  word_t *word;
  size_t word_pos;
  size_t quote_pos;

  char *buf;
  size_t len;
  size_t bcap;
  quote_t bq;
} lex_ctx;

void word_free(word_t *w) {
  if (!w) {
    return;
  }
  segment_t *s = w->segments;
  while (s) {
    segment_t *next = s->next;
    free(s->text);
    free(s);
    s = next;
  }
  free(w);
}

void tokens_free(token_t *tokens, size_t count) {
  for (size_t i = 0; i < count; i++) {
    word_free(tokens[i].word);
  }
  free(tokens);
}

static void ensure_word(lex_ctx *c) {
  if (c->word) {
    return;
  }
  c->word = xmalloc(sizeof *c->word);
  c->word->segments = NULL;
  c->word->quoted_or_escaped = 0;
  c->word->next = NULL;
  c->word_pos = c->i;
}

static void buf_add(lex_ctx *c, char ch) {
  ensure_word(c);
  if (c->len + 2 > c->bcap) {
    c->bcap = c->bcap ? c->bcap * 2 : 64;
    c->buf = xrealloc(c->buf, c->bcap);
  }
  c->buf[c->len++] = ch;
  c->buf[c->len] = '\0';
}

static void flush_segment(lex_ctx *c) {
  if (c->len == 0) {
    return;
  }
  segment_t *s = xmalloc(sizeof *s);
  s->text = xstrdup(c->buf);
  s->quote = c->bq;
  s->next = NULL;
  segment_t **tail = &c->word->segments;
  while (*tail) {
    tail = &(*tail)->next;
  }
  *tail = s;
  c->len = 0;
}

static void add_token(lex_ctx *c, token_type_t type, size_t pos, word_t *w) {
  if (c->n == c->cap) {
    c->cap = c->cap ? c->cap * 2 : 8;
    c->arr = xrealloc(c->arr, c->cap * sizeof *c->arr);
  }
  c->arr[c->n].type = type;
  c->arr[c->n].position = pos;
  c->arr[c->n].word = w;
  c->n++;
}

static void flush_word(lex_ctx *c) {
  flush_segment(c);
  if (!c->word)
    return;
  add_token(c, TOK_WORD, c->word_pos, c->word);
  c->word = NULL;
}

static void ctx_cleanup(lex_ctx *c) {
  for (size_t k = 0; k < c->n; k++)
    word_free(c->arr[k].word);
  free(c->arr);
  word_free(c->word);
  free(c->buf);
}

static int lex_fail(lex_ctx *c, parse_error_t *err, size_t pos,
                    const char *msg) {
  ctx_cleanup(c);
  err->position = pos;
  err->message = msg;
  return -1;
}

int lex_line(const char *line, token_t **tokens, size_t *count,
             parse_error_t *err) {
  lex_ctx c = {0};
  c.line = line;
  state_t state = NORMAL;
  for (c.i = 0; c.line[c.i] != '\0'; c.i++) {
    char ch = c.line[c.i];
    if (state == SINGLE) {
      if (ch == '\'') {
        flush_segment(&c);
        c.bq = Q_NONE;
        state = NORMAL;
      } else {
        buf_add(&c, ch);
      }
      continue;
    }

    if (state == DOUBLE) {
      if (ch == '"') {
        flush_segment(&c);
        c.bq = Q_NONE;
        state = NORMAL;
      } else if (ch == '\\' &&
                 (c.line[c.i + 1] == '$' || c.line[c.i + 1] == '"' ||
                  c.line[c.i + 1] == '\\')) {
        flush_segment(&c);
        c.bq = Q_SINGLE;
        buf_add(&c, c.line[c.i + 1]);
        flush_segment(&c);
        c.bq = Q_DOUBLE;
        c.i++;
      } else {
        buf_add(&c, ch);
      }
      continue;
    }
    if (ch == ' ' || ch == '\t') {
      flush_word(&c);
    } else if (ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == ';' ||
               ch == '(' || ch == ')') {
      flush_word(&c);
      char nx = c.line[c.i + 1];
      if (ch == '|') {
        if (nx == '|') {
          return lex_fail(&c, err, c.i, "котя не понимает этот оператор(");
        }
        add_token(&c, TOK_PIPE, c.i, NULL);
      } else if (ch == '&') {
        if (nx == '&' || nx == '>') {
          return lex_fail(&c, err, c.i, "котя не понимает этот оператор(");
        }
        add_token(&c, TOK_AMP, c.i, NULL);
      } else if (ch == '<') {
        if (nx == '<') {
          return lex_fail(&c, err, c.i, "котя не понимает этот оператор(");
        }
        add_token(&c, TOK_LT, c.i, NULL);
      } else if (ch == '>') {
        if (nx == '>') {
          add_token(&c, TOK_DGT, c.i, NULL);
          c.i++;
        } else {
          add_token(&c, TOK_GT, c.i, NULL);
        }
      } else if (ch == ';') {
        add_token(&c, TOK_SEMI, c.i, NULL);
      } else {
        return lex_fail(&c, err, c.i, "котя не понимает этот оператор(");
      }

    } else if (ch == '#' && !c.word) {
      break;

    } else if (ch == '\'') {
      flush_segment(&c);
      ensure_word(&c);
      c.word->quoted_or_escaped = 1;
      c.quote_pos = c.i;
      c.bq = Q_SINGLE;
      state = SINGLE;

    } else if (ch == '"') {
      flush_segment(&c);
      ensure_word(&c);
      c.word->quoted_or_escaped = 1;
      c.quote_pos = c.i;
      c.bq = Q_DOUBLE;
      state = DOUBLE;

    } else if (ch == '\\') {
      if (c.line[c.i + 1] == '\0') {
        return lex_fail(&c, err, c.i, "backslash в конце строчки...");
      }
      ensure_word(&c);
      c.word->quoted_or_escaped = 1;
      flush_segment(&c);
      c.bq = Q_SINGLE;
      buf_add(&c, c.line[c.i + 1]);
      flush_segment(&c);
      c.bq = Q_NONE;
      c.i++;

    } else {
      buf_add(&c, ch);
    }
  }
  if (state != NORMAL) {
    return lex_fail(&c, err, c.quote_pos, "Незакрытая кавычка((()))");
  }
  flush_word(&c);
  add_token(&c, TOK_EOF, c.i, NULL);
  *tokens = c.arr;
  *count = c.n;
  free(c.buf);
  return 0;
}

void tokens_dump(const token_t *tokens, size_t count) {
  for (size_t i = 0; i < count; i++) {
    const token_t *t = &tokens[i];
    printf("[%zu] ", t->position);
    switch (t->type) {
    case TOK_WORD:
      printf("WORD");
      for (segment_t *s = t->word->segments; s; s = s->next) {
        char q = (s->quote == Q_SINGLE)   ? 'S'
                 : (s->quote == Q_DOUBLE) ? 'D'
                                          : 'N';
        printf(" {%s|%c}", s->text, q);
      }
      if (t->word->quoted_or_escaped) {
        printf(" (qe)");
      }
      break;
    case TOK_PIPE:
      printf("PIPE");
      break;
    case TOK_LT:
      printf("LT");
      break;
    case TOK_GT:
      printf("GT");
      break;
    case TOK_DGT:
      printf("DGT");
      break;
    case TOK_AMP:
      printf("AMP");
      break;
    case TOK_SEMI:
      printf("SEMI");
      break;
    case TOK_EOF:
      printf("EOF");
      break;
    }
    printf("\n");
  }
}