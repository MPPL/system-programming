#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

static int is_prime(int n) {
    if (n < 2) return 0;
    if (n == 2) return 1;
    if (n % 2 == 0) return 0;
    for (int i = 3; i <= n / i; i += 2)
        if (n % i == 0) return 0;
    return 1;
}

static int send_value(pid_t parent, int sig, int value) {
    union sigval v;
    v.sival_int = value;
    for (;;) {
        if (sigqueue(parent, sig, v) == 0) return 0;
        if (errno == EINTR) continue;
        if (errno == EAGAIN) {
            /* The parent is draining the real-time signal queue. */
            struct timespec delay = { .tv_sec = 0, .tv_nsec = 1000000 };
            nanosleep(&delay, NULL);
            continue;
        }
        perror("sigqueue");
        return -1;
    }
}

static void child_work(int low, int high, pid_t parent) {
    int count = 0;
    for (int x = low; x <= high; ++x) {
        if (is_prime(x)) {
            if (send_value(parent, SIGRTMIN, x) < 0) _exit(2);
            ++count;
        }
        if (x == INT_MAX) break;
    }
    if (send_value(parent, SIGRTMIN + 1, count) < 0) _exit(2);
    _exit(0);
}

static int parse_int(const char *s, int *out) {
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno || !end || *end || v < INT_MIN || v > INT_MAX) return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <range_start> <range_end> <processes>\n", argv[0]);
        return 1;
    }

    int start, end, n;
    if (parse_int(argv[1], &start) || parse_int(argv[2], &end) ||
        parse_int(argv[3], &n) || n < 1 || n > 128 || start > end) {
        fprintf(stderr, "Invalid arguments. Require start <= end and 1 <= processes <= 128.\n");
        return 1;
    }
    if (SIGRTMIN + 1 > SIGRTMAX) {
        fprintf(stderr, "not enough real-time signals.\n");
        return 1;
    }

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN);
    sigaddset(&set, SIGRTMIN + 1);
    if (sigprocmask(SIG_BLOCK, &set, NULL) < 0) {
        perror("sigprocmask");
        return 1;
    }

    pid_t *pids = calloc((size_t)n, sizeof(*pids));
    if (!pids) { perror("calloc"); return 1; }

    long long length = (long long)end - (long long)start + 1;
    int created = 0;
    for (int i = 0; i < n; ++i) {
        long long lo = (long long)start + length * i / n;
        long long hi = (long long)start + length * (i + 1) / n - 1;
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            break;
        }
        if (pid == 0) child_work((int)lo, (int)hi, getppid());
        pids[i] = pid;
        ++created;
    }

    if (created != n) {
        for (int i = 0; i < created; ++i) kill(pids[i], SIGTERM);
        for (int i = 0; i < created; ++i) waitpid(pids[i], NULL, 0);
        free(pids);
        return 1;
    }

    long long received_count = 0;
    long long reported_count = 0;
    int completed = 0;
    printf("Prime numbers in [%d, %d]:\n", start, end);
    fflush(stdout);

    while (completed < n) {
        siginfo_t info;
        int sig = sigwaitinfo(&set, &info);
        if (sig < 0) {
            if (errno == EINTR) continue;
            perror("sigwaitinfo");
            break;
        }
        if (sig == SIGRTMIN) {
            printf("%d\n", info.si_value.sival_int);
            ++received_count;
            fflush(stdout);
        } else if (sig == SIGRTMIN + 1) {
            reported_count += info.si_value.sival_int;
            ++completed;
        }
    }

    int child_errors = 0;
    for (int i = 0; i < n; ++i) {
        int status;
        if (waitpid(pids[i], &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
            ++child_errors;
    }

    printf("\nTotal primes reported by children: %lld\n", reported_count);
    printf("Prime signals received by parent:  %lld\n", received_count);
    printf("Verification: %s\n",(received_count == reported_count && child_errors == 0) ? "OK" : "FAILED");
    if (child_errors) fprintf(stderr, "Warning: %d child process(es) did not exit normally.\n", child_errors);

    free(pids);
    return (received_count == reported_count && child_errors == 0) ? 0 : 1;
}
