#include "expand.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *s;
  size_t len, cap;
} sb_t;

static void sb_addn(sb_t *b, const char *s, size_t n) {
  if (b->len + n + 1 > b->cap) {
    size_t nc = b->cap ? b->cap * 2 : 64;
    while (nc < b->len + n + 1) {
      nc *= 2;
    }
    b->s = xrealloc(b->s, nc);
    b->cap = nc;
  }
  memcpy(b->s + b->len, s, n);
  b->len += n;
  b->s[b->len] = '\0';
}

static void sb_add(sb_t *b, const char *s) { sb_addn(b, s, strlen(s)); }
static void sb_addc(sb_t *b, char c) { sb_addn(b, &c, 1); }

static int name_start(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static int name_char(char c) { return name_start(c) || (c >= '0' && c <= '9'); }

static void expand_dollar(sb_t *b, const char *t, shell_t *sh) {
  for (size_t i = 0; t[i];) {
    if (t[i] != '$') {
      sb_addc(b, t[i]);
      i++;
      continue;
    }
    char nx = t[i + 1];
    if (nx == '?') {
      char num[32];
      snprintf(num, sizeof num, "%d", sh->last_status);
      sb_add(b, num);
      i += 2;
    } else if (name_start(nx)) {
      size_t j = i + 1;
      while (name_char(t[j])) {
        j++;
      }
      size_t nlen = j - (i + 1);
      char *name = xmalloc(nlen + 1);
      memcpy(name, t + i + 1, nlen);
      name[nlen] = '\0';
      const char *val = getenv(name);
      if (val) {
        sb_add(b, val);
      }
      free(name);
      i = j;
    } else {
      sb_addc(b, '$');
      i++;
    }
  }
}

static char *expand_word(shell_t *sh, const word_t *w) {
  sb_t b = {0};
  int first = 1;
  for (const segment_t *s = w->segments; s; s = s->next) {
    const char *t = s->text;
    if (first && s->quote == Q_NONE && t[0] == '~' &&
        (t[1] == '\0' || t[1] == '/')) {
      const char *home = getenv("HOME");
      if (home) {
        sb_add(&b, home);
        t++;
      }
    }
    first = 0;
    if (s->quote == Q_SINGLE) {
      sb_add(&b, t);
    } else {
      expand_dollar(&b, t, sh);
    }
  }
  return b.s ? b.s : xstrdup("");
}

int expand_pipeline(shell_t *sh, const pipeline_t *pl, exec_plan_t *plan) {
  plan->background = pl->background;
  plan->n_cmds = 0;
  plan->cmds = NULL;
  size_t n = 0;
  for (const command_t *c = pl->commands; c; c = c->next) {
    n++;
  }
  plan->cmds = xmalloc(n * sizeof *plan->cmds);
  plan->n_cmds = n;
  size_t i = 0;
  for (const command_t *c = pl->commands; c; c = c->next, i++) {
    plan_command_t *pc = &plan->cmds[i];
    pc->redirs = NULL;
    pc->n_redirs = 0;
    size_t cap = 8;
    size_t k = 0;
    pc->argv = xmalloc(cap * sizeof *pc->argv);
    for (const word_t *w = c->words; w; w = w->next) {
      char *s = expand_word(sh, w);
      if (s[0] == '\0' && !w->quoted_or_escaped) {
        free(s);
        continue;
      }
      if (k + 1 >= cap) {
        cap *= 2;
        pc->argv = xrealloc(pc->argv, cap * sizeof *pc->argv);
      }
      pc->argv[k++] = s;
    }
    pc->argv[k] = NULL;
    size_t rn = 0;
    for (const redir_t *r = c->redirs; r; r = r->next) {
      rn++;
    }
    pc->n_redirs = rn;
    pc->redirs = rn ? xmalloc(rn * sizeof *pc->redirs) : NULL;
    size_t j = 0;
    for (const redir_t *r = c->redirs; r; r = r->next, j++) {
      char *t = expand_word(sh, r->target);
      if (t[0] == '\0' && !r->target->quoted_or_escaped) {
        free(t);
        t = NULL;
      }
      pc->redirs[j].type = r->type;
      pc->redirs[j].target = t;
    }
  }
  return 0;
}

void exec_plan_free(exec_plan_t *plan) {
  if (!plan) {
    return;
  }
  for (size_t i = 0; i < plan->n_cmds; i++) {
    plan_command_t *pc = &plan->cmds[i];

    if (pc->argv) {
      for (size_t k = 0; pc->argv[k]; k++) {
        free(pc->argv[k]);
      }
      free(pc->argv);
    }
    for (size_t j = 0; j < pc->n_redirs; j++) {
      free(pc->redirs[j].target);
    }
    free(pc->redirs);
  }
  free(plan->cmds);
  plan->cmds = NULL;
  plan->n_cmds = 0;
}

void exec_plan_dump(const exec_plan_t *plan) {
  printf("plan: %zu cmd%s\n", plan->n_cmds,
         plan->background ? " [background]" : "");
  for (size_t i = 0; i < plan->n_cmds; i++) {
    const plan_command_t *pc = &plan->cmds[i];

    printf("  cmd %zu argv:", i + 1);
    for (size_t k = 0; pc->argv && pc->argv[k]; k++)
      printf(" [%s]", pc->argv[k]);
    printf("\n");

    for (size_t j = 0; j < pc->n_redirs; j++) {
      const char *op = (pc->redirs[j].type == R_IN)    ? "<"
                       : (pc->redirs[j].type == R_OUT) ? ">"
                                                       : ">>";
      printf("    redir %s %s\n", op,
             pc->redirs[j].target ? pc->redirs[j].target : "(ambiguous)");
    }
  }
}
