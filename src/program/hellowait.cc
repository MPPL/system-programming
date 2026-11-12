#include <stdio.h>
#include <unistd.h>
#include <string.h>

int main(int argc, char** argv){

    if(argc == 2){
        if(strcmp(argv[1],"is_execl") == 0){
            printf("I am execl!\n");
        }
    }
    printf("after:\nPID: `%d` | PPID: `%d`\n", getpid(), getppid());

    return 0;
}