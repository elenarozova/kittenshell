#include "redirect.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int open_for_redir(redir_type_t type, const char *path) {
  int flags;
  switch (type) {
  case R_IN:
    flags = O_RDONLY;
    break;
  case R_OUT:
    flags = O_WRONLY | O_CREAT | O_TRUNC;
    break;
  case R_APPEND:
    flags = O_WRONLY | O_CREAT | O_APPEND;
    break;
  default:
    errno = EINVAL;
    return -1;
  }
  int fd = open(path, flags, 0666);
  if (fd < 0)
    fprintf(stderr, "kittenshell: %s: %s\n", path, strerror(errno));
  return fd;
}

int apply_plan_redirs(const plan_redir_t *redirs, size_t n) {
  for (size_t i = 0; i < n; i++) {
    const plan_redir_t *r = &redirs[i];
    if (!r->target) {
      fprintf(stderr, "kittenshell: ambiguous redirect\n");
      return -1;
    }
    int fd = open_for_redir(r->type, r->target);
    if (fd < 0) {
      return -1;
    }
    int target_fd = (r->type == R_IN) ? STDIN_FILENO : STDOUT_FILENO;
    if (dup2(fd, target_fd) < 0) {
      fprintf(stderr, "kittenshell: dup2: %s\n", strerror(errno));
      close(fd);
      return -1;
    }
    if (fd != target_fd)
      close(fd);
  }
  return 0;
}

int save_fd(int fd) {
  int saved = fcntl(fd, F_DUPFD_CLOEXEC, 10);
  if (saved < 0)
    fprintf(stderr, "kittenshell: fcntl: %s\n", strerror(errno));
  return saved;
}

void restore_fd(int saved_fd, int target_fd) {
  if (saved_fd < 0)
    return;
  if (dup2(saved_fd, target_fd) < 0)
    fprintf(stderr, "kittenshell: dup2: %s\n", strerror(errno));
  close(saved_fd);
}