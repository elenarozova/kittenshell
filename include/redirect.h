#ifndef REDIRECT_H
#define REDIRECT_H

#include "expand.h"

int apply_plan_redirs(const plan_redir_t *redirs, size_t n);

int save_fd(int fd);

void restore_fd(int saved_fd, int target_fd);

#endif