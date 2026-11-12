#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <stdbool.h>

int main(int argc, char** argv){


    printf("PID: `%d` | PPID: `%d`\n", getpid(), getppid());
    pid_t f = fork();
    if(f < 0){
        perror("fork()");
        exit(1);
    }
    if(f == 0){
        printf("before\n");
        printf("PPID: `%d`\n", getppid());
    }
    sleep(1);
    if(f > 0){
        exit(0);
    }
    sleep(1);
    if(f == 0){
        printf("after\n");
        printf("PPID: `%d`\n", getppid());
    }
    while(wait(NULL) > 0);

    return 0;
}