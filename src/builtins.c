#include "builtins.h"
#include "utils.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <readline/history.h> 

extern char **environ;

static int flush_out(const char *cmd) {
  int bad = (fflush(stdout) == EOF) || ferror(stdout);
  if (bad) {
    fprintf(stderr, "kittenshell: %s: ошибка при записи\n", cmd);
    clearerr(stdout);
    return 1;
  }
  return 0;
}

static int bi_history(shell_t *sh, char **argv) {
  (void)sh;
  if (argv[1]) {
    fprintf(stderr,
            "kittenshell: history: котику столько аргументов не нужно\n");
    return 1;
  }
  HIST_ENTRY **list = history_list();
  if (!list)
    return flush_out("history");
  for (int i = 0; list[i]; i++)
    printf("%5d  %s\n", history_base + i, list[i]->line);
  return flush_out("history");
}

static int bi_pwd(shell_t *sh, char **argv) {
  (void)sh;
  if (argv[1]) {
    fprintf(stderr, "kittenshell: pwd: котику столько аргументов не нужно\n");
    return 1;
  }
  char *cwd = xgetcwd();
  if (!cwd) {
    fprintf(stderr, "kittenshell: pwd: %s\n", strerror(errno));
    return 1;
  }
  printf("%s\n", cwd);
  free(cwd);
  return flush_out("pwd");
}

static int bi_echo(shell_t *sh, char **argv) {
  (void)sh;
  size_t i = 1;
  int newline = 1;
  if (argv[1] && strcmp(argv[1], "-n") == 0) {
    newline = 0;
    i = 2;
  }
  int first = 1;
  for (; argv[i]; i++) {
    if (!first) {
      putchar(' ');
    }
    fputs(argv[i], stdout);
    first = 0;
  }
  if (newline)
    putchar('\n');
  return flush_out("echo");
}

static int bi_env(shell_t *sh, char **argv) {
  (void)sh;
  if (argv[1]) {
    fprintf(stderr, "kittenshell: env: котику столько аргументов не нужно\n");
    return 1;
  }
  for (size_t i = 0; environ && environ[i]; i++)
    printf("%s\n", environ[i]);
  return flush_out("env");
}

static int put_env(const char *name, const char *value) {
  if (setenv(name, value, 1) == 0) {
    return 0;
  }
  fprintf(stderr, "kittenshell: cd: setenv %s: %s\n", name, strerror(errno));
  return 1;
}

static int bi_cd(shell_t *sh, char **argv) {
  (void)sh;
  if (argv[1] && argv[2]) {
    fprintf(stderr, "kittenshell: cd: котику столько аргументов не нужно\n");
    return 1;
  }
  const char *target;
  int show_path = 0;
  if (!argv[1]) {
    target = getenv("HOME");
    if (!target || !*target) {
      fprintf(stderr,
              "kittenshell: cd: к сожалению котик не смог пойти домой((\n");
      return 1;
    }
  } else if (strcmp(argv[1], "-") == 0) {
    target = getenv("OLDPWD");
    if (!target || !*target) {
      fprintf(stderr,
              "kittenshell: cd: коть не смог перейти по предыдущему пути\n");
      return 1;
    }
    show_path = 1;
  } else {
    target = argv[1];
  }
  char *old = xgetcwd();
  if (!old) {
    const char *pwd = getenv("PWD");
    old = xstrdup(pwd ? pwd : "");
  }
  if (chdir(target) < 0) {
    fprintf(stderr, "kittenshell: cd: %s: %s\n", target, strerror(errno));
    free(old);
    return 1;
  }
  char *new = xgetcwd();
  if (!new) {
    fprintf(stderr,
            "kittenshell: cd: warning: котик не смог получить путь текущей "
            "директории: %s\n",
            strerror(errno));
    if (unsetenv("PWD") < 0)
      fprintf(stderr,
              "kittenshell: cd: проверка путь к текущей директории: %s\n",
              strerror(errno));
    put_env("OLDPWD", old);
    free(old);
    return 1;
  }
  int rc = 0;
  rc |= put_env("OLDPWD", old);
  rc |= put_env("PWD", new);
  if (show_path) {
    printf("%s\n", new);
    if (flush_out("cd") != 0)
      rc = 1;
  }
  free(old);
  free(new);
  return rc;
}

static int name_cmp(const char *x, const char *y) {
  for (;;) {
    char cx = (*x == '=') ? '\0' : *x;
    char cy = (*y == '=') ? '\0' : *y;
    if (cx != cy)
      return (unsigned char)cx - (unsigned char)cy;
    if (cx == '\0')
      return 0; /* имена равны */
    x++;
    y++;
  }
}

static int env_name_cmp(const void *a, const void *b) {
  const char *x = *(const char *const *)a;
  const char *y = *(const char *const *)b;
  return name_cmp(x, y);
}

static int export_print_all(void) {
  size_t n = 0;
  for (char **e = environ; e && *e; e++)
    n++;

  const char **arr = xmalloc(n * sizeof *arr); /* указатели, не копии */
  for (size_t i = 0; i < n; i++)
    arr[i] = environ[i];
  qsort(arr, n, sizeof *arr, env_name_cmp);
  for (size_t i = 0; i < n; i++)
    printf("%s\n", arr[i]);
  free(arr);
  return flush_out("export");
}

static int bi_export(shell_t *sh, char **argv) {
  (void)sh;
  if (!argv[1])
    return export_print_all();
  int rc = 0;
  for (size_t i = 1; argv[i]; i++) {
    const char *arg = argv[i];
    const char *eq = strchr(arg, '=');
    size_t nlen = eq ? (size_t)(eq - arg) : strlen(arg);
    char *name = xmalloc(nlen + 1);
    memcpy(name, arg, nlen);
    name[nlen] = '\0';

    if (!valid_var_name(name)) {
      fprintf(stderr,
              "kittenshell: export: `%s': некорректное имя переменной\n", arg);
      rc = 1;
    } else if (eq) {
      if (setenv(name, eq + 1, 1) < 0) {
        fprintf(stderr, "kittenshell: export: %s: %s\n", name, strerror(errno));
        rc = 1;
      }
    }
    free(name);
  }
  return rc;
}

static int bi_unset(shell_t *sh, char **argv) {
  (void)sh;
  int rc = 0;
  for (size_t i = 1; argv[i]; i++) {
    const char *arg = argv[i];
    if (!valid_var_name(arg)) {
      fprintf(stderr, "kittenshell: unset: `%s': некорректное имя переменной\n",
              arg);
      rc = 1;
      continue;
    }
    if (unsetenv(arg) < 0) {
      fprintf(stderr, "kittenshell: unset: %s: %s\n", arg, strerror(errno));
      rc = 1;
    }
  }
  return rc;
}

static int bi_exit(shell_t *sh, char **argv) {
  if (!argv[1]) {
    sh->should_exit = 1;
    sh->exit_status = sh->last_status;
    return sh->last_status;
  }
  char *end;
  errno = 0;
  long n = strtol(argv[1], &end, 10);
  int bad_number = (*end != '\0') || (errno == ERANGE);

  if (bad_number) {
    fprintf(stderr, "kittenshell: exit: %s: коте нужен числовой аргумент :(\n",
            argv[1]);
    sh->should_exit = 1;
    sh->exit_status = 2;
    return 2;
  }
  if (argv[2]) {
    fprintf(stderr, "kittenshell: exit: коте не нужно столько аргументов\n");
    return 1;
  }

  int code = (int)(unsigned char)n;
  sh->should_exit = 1;
  sh->exit_status = code;
  return code;
}

static const builtin_t g_builtins[] = {
    {"cd", bi_cd},   {"export", bi_export}, {"unset", bi_unset},
    {"pwd", bi_pwd}, {"echo", bi_echo},     {"history", bi_history},
    {"env", bi_env}, {"exit", bi_exit},     {NULL, NULL}};

int is_builtin(const char *name) {
  if (!name) {
    return 0;
  }
  for (size_t i = 0; g_builtins[i].name; i++) {
    if (strcmp(g_builtins[i].name, name) == 0) {
      return 1;
    }
  }
  return 0;
}

int run_builtin(shell_t *sh, char **argv) {
  for (size_t i = 0; g_builtins[i].name; i++) {
    if (strcmp(g_builtins[i].name, argv[0]) == 0) {
      return g_builtins[i].fn(sh, argv);
    }
  }
  return 127;
}