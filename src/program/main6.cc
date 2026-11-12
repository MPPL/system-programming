#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <sched.h>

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

        struct sched_param param;

        param.sched_priority = 10;

        if(sched_setscheduler(0, SCHED_RR, &param) == -1){
            perror("sched_setscheduler(0, SCHED_RR, &param)");
        } else {
            printf("sched_pol changed top SCHED_RR, with priority of 10\n");

            param.sched_priority = 15;

            if(sched_setparam(0, &param) == -1) {
                perror("sched_setparam(0, &param)");
            } else {
                printf("priority changed to 15\n");
            }
        }

        int policy = sched_getscheduler(0);

        if(policy >= 0) {
            printf("Current policy: ");
            switch(policy){
                case SCHED_RR:{
                    printf("SCHED_RR\n");
                    break;
                }
                case SCHED_FIFO:{
                    printf("SCHED_FIFO\n");
                    break;
                }
                case SCHED_OTHER:{
                    printf("SCHED_OTHER\n");
                    break;
                }
            }
        }

        if(sched_getparam(0, &param) == 0) {
            printf("current priority: %d\n",param.sched_priority);
        }

        printf("Child finished\n");
    }

    while(wait(NULL) > 0);

    return 0;
}