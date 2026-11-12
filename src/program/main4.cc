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
    sleep(1);
    if(f > 0){
        system("ps -l");
    }
    sleep(1);
    if(f == 0){
        printf("before:\nPID: `%d` | PPID: `%d`\n", getpid(), getppid());
        execl("./hellowait","./hellowait","is_execl",NULL);
    }
    sleep(1);
    if(f > 0){
        system("ps -l");
    }
    sleep(1);
    while(wait(NULL) > 0);

    return 0;
}