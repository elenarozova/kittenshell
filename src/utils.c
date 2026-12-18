#include "utils.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void oom(void) {
  fprintf(stderr, "kittenshell: кот не хватает памяти\n");
  exit(1);
}

void *xmalloc(size_t size) {
  void *p = malloc(size);
  if (!p)
    oom();
  return p;
}

void *xrealloc(void *ptr, size_t size) {
  void *tmp = realloc(ptr, size);
  if (!tmp)
    oom();
  return tmp;
}

char *xstrdup(const char *s) {
  char *p = strdup(s);
  if (!p)
    oom();
  return p;
}

char *xgetcwd(void) {
  size_t cap = 256;
  for (;;) {
    char *buf = xmalloc(cap);
    if (getcwd(buf, cap)) {
      return buf;
    }
    int e = errno;
    free(buf);
    if (e != ERANGE) {
      errno = e;
      return NULL;
    }
    cap *= 2;
  }
}

int is_name_start(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

int is_name_char(char c) { return is_name_start(c) || (c >= '0' && c <= '9'); }

int valid_var_name(const char *s) {
  if (!s || !is_name_start(s[0]))
    return 0;
  for (size_t i = 1; s[i]; i++)
    if (!is_name_char(s[i]))
      return 0;
  return 1;
}