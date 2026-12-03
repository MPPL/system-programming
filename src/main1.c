#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>

#define MAX_DEPTH 4
static int depth = 0;

void forking(){
    for(size_t i = 0; i < 2; ++i){
        pid_t f = fork();
        if(f < 0){
            perror("fork()");
            exit(1);
        }
        if(f == 0){
            depth++;
            if(depth < MAX_DEPTH){
                forking();
            }
        }
    }
}

int main(int argc, char** argv){

    srand(getpid());
    int wt = rand() % 10 + 1;
    forking();
    printf("PID: `%d` | PPID: `%d` | depth: `%d`\n", getpid(), getppid(), depth);
    sleep(wt);
    while(wait(NULL) > 0);
    printf("Visible Processes:\n");
    system("ps -f");

    return 0;
}