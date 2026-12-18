#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>

void *xmalloc(size_t size);
void *xrealloc(void *ptr, size_t size);
char *xstrdup(const char *s);
char *xgetcwd(void);

int is_name_start(char c);
int is_name_char(char c);
int valid_var_name(const char *s);

#endif