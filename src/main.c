#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "shell.h"

int main(int argc, char **argv){
    shell_t sh = {0};
    sh.interactive = isatty(STDIN_FILENO);
    if (argc == 3 && strcmp(argv[1], "-c") == 0){
        printf("Мурлычу %s\n", argv[2]);
        return 0;
    }
    while (!sh.should_exit){
        if (sh.interactive){
            printf("kittenshell$ ");
            fflush(stdout);
        }
        char *line = NULL;
        size_t cap = 0;
        ssize_t len = getline(&line, &cap, stdin); //Выделяем память, надо не забыть про free...
        if (len == -1) {//Ctrl+D или конец файла
            free(line);
            break;
        }
        if (len > 0 && line[len - 1] == '\n') {  //Убираем \n
            line[len - 1] = '\0';
            len--;
        }
        if (len == 0) {
            free(line);
            continue;
        }
        printf("Дали коте: [%s]\n", line);
        free(line); //Не забыли)))
    }
    return sh.exit_status;
    
}