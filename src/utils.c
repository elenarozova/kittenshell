#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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