#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <stdbool.h>

int main(int argc, char** argv){

    pid_t f = fork();
    if(f < 0){
        perror("fork()");
        exit(1);
    }
    if(f > 0){
        printf("Parent PID: %d\n", getpid());
        wait(NULL);
    }
    if(f == 0){
        printf("Child:\n");
        printf("PID: `%d`\n", getpid());

        int priority = getpriority(PRIO_PROCESS, 0);
        printf("niceness then: `%d`\n", priority);

        if(setpriority(PRIO_PROCESS, 0, 10) == -1){
            perror("setpriority()");
            exit(1);
        }
        priority = getpriority(PRIO_PROCESS, 0);
        printf("niceness now: `%d`\n", priority);

        printf("Child finished\n");
    }

    while(wait(NULL) > 0);

    return 0;
}