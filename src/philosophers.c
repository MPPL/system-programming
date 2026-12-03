#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

#define PHILOSOPHERS 5
#define THINKING 0
#define HUNGRY   1
#define EATING   2

static int random_seconds(void) {
    return rand() % 6; /* 0..5 seconds */
}

static void philosopher(int id, pid_t waiter, int rounds) {
    sigset_t grant_set;
    sigemptyset(&grant_set);
    sigaddset(&grant_set, SIGRTMIN + 2);
    if (sigprocmask(SIG_BLOCK, &grant_set, NULL) < 0) _exit(2);

    srand((unsigned)(time(NULL) ^ (getpid() << 16)));
    int left = id;
    int right = (id + 1) % PHILOSOPHERS;

    for (int r = 0; r < rounds; ++r) {
        int t = random_seconds();
        printf("philosopher_%d: thinking (%d s)\n", id + 1, t);
        fflush(stdout);
        sleep((unsigned)t);

        printf("philosopher_%d: hungry\n", id + 1);
        fflush(stdout);

        union sigval value;
        value.sival_int = id;
        if (sigqueue(waiter, SIGRTMIN, value) < 0) _exit(2);

        int sig;
        do {
            sig = sigwaitinfo(&grant_set, NULL);
        } while (sig < 0 && errno == EINTR);
        if (sig != SIGRTMIN + 2) _exit(2);

        printf("philosopher_%d: takes forks: %d and %d\n",
               id + 1, left + 1, right + 1);
        printf("philosopher_%d: eating\n", id + 1);
        fflush(stdout);
        sleep((unsigned)random_seconds());

        printf("philosopher_%d: releases forks: %d and %d\n",
               id + 1, left + 1, right + 1);
        fflush(stdout);
        value.sival_int = id;
        if (sigqueue(waiter, SIGRTMIN + 1, value) < 0) _exit(2);
    }

    union sigval value;
    value.sival_int = id;
    (void)sigqueue(waiter, SIGRTMIN + 3, value);
    _exit(0);
}

static void remove_queue_item(int queue[], int *count, int position) {
    for (int j = position; j < *count - 1; ++j) queue[j] = queue[j + 1];
    --(*count);
}

static void waiter_schedule(int queue[], int *qcount, int state[],
                            int fork_busy[], pid_t pids[]) {
    int i = 0;
    while (i < *qcount) {
        int id = queue[i];
        int left = id;
        int right = (id + 1) % PHILOSOPHERS;
        if (state[id] == HUNGRY && !fork_busy[left] && !fork_busy[right]) {
            fork_busy[left] = fork_busy[right] = 1;
            state[id] = EATING;
            if (kill(pids[id], SIGRTMIN + 2) < 0) {
                perror("waiter: kill grant");
            }
            remove_queue_item(queue, qcount, i);
        } else {
            ++i;
        }
    }
}

int main(int argc, char **argv) {
    int rounds = 3;
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [rounds_per_philosopher]\n", argv[0]);
        return 1;
    }
    if (argc == 2) {
        char *end = NULL;
        long v = strtol(argv[1], &end, 10);
        if (!end || *end || v < 1 || v > 1000) {
            fprintf(stderr, "Rounds must be an integer from 1 to 1000.\n");
            return 1;
        }
        rounds = (int)v;
    }
    if (SIGRTMIN + 3 > SIGRTMAX) {
        fprintf(stderr, "This system does not provide enough real-time signals.\n");
        return 1;
    }

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN);
    sigaddset(&set, SIGRTMIN + 1);
    sigaddset(&set, SIGRTMIN + 3);
    if (sigprocmask(SIG_BLOCK, &set, NULL) < 0) {
        perror("sigprocmask");
        return 1;
    }

    pid_t pids[PHILOSOPHERS];
    int created = 0;
    for (int i = 0; i < PHILOSOPHERS; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            for (int j = 0; j < created; ++j) kill(pids[j], SIGTERM);
            for (int j = 0; j < created; ++j) waitpid(pids[j], NULL, 0);
            return 1;
        }
        if (pid == 0) philosopher(i, getppid(), rounds);
        pids[i] = pid;
        ++created;
    }

    int state[PHILOSOPHERS] = { THINKING, THINKING, THINKING, THINKING, THINKING };
    int fork_busy[PHILOSOPHERS] = { 0, 0, 0, 0, 0 };
    int queue[PHILOSOPHERS];
    int qcount = 0;
    int finished = 0;

    while (finished < PHILOSOPHERS) {
        siginfo_t info;
        int sig = sigwaitinfo(&set, &info);
        if (sig < 0) {
            if (errno == EINTR) continue;
            perror("waiter: sigwaitinfo");
            break;
        }

        int id = info.si_value.sival_int;
        if (id < 0 || id >= PHILOSOPHERS) continue;

        if (sig == SIGRTMIN) {
            if (state[id] == THINKING && qcount < PHILOSOPHERS) {
                state[id] = HUNGRY;
                queue[qcount++] = id;
            }
        } else if (sig == SIGRTMIN + 1) {
            int left = id;
            int right = (id + 1) % PHILOSOPHERS;
            fork_busy[left] = fork_busy[right] = 0;
            state[id] = THINKING;
        } else if (sig == SIGRTMIN + 3) {
            ++finished;
        }

        waiter_schedule(queue, &qcount, state, fork_busy, pids);
    }

    int errors = 0;
    for (int i = 0; i < PHILOSOPHERS; ++i) {
        int status;
        if (waitpid(pids[i], &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
            ++errors;
    }
    printf("Waiter: all philosophers finished. Child errors: %d\n", errors);
    return errors ? 1 : 0;
}
