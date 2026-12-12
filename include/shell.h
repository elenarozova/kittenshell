#ifndef SHELL_H
#define SHELL_H
#include <stddef.h> 
#include <sys/types.h> 

typedef struct {
    int   last_status;     //$? -код выхода последней команды
    int   interactive;     //1 если мы в терминале, 0 если ввод из файла или пайпа
    int   should_exit;     //нужно ли выйти из цикла шела(Ctrl+D или exit)
    int   exit_status;     //с каким кодом выходить
} shell_t;

#endif