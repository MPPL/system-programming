#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/shm.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <stdatomic.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <stdbool.h>
#include <errno.h>
#include <termios.h>

#define FILE_LOG "log2.txt"

static bool enable_raw_key_mode(struct termios *orig){
    if(!isatty(STDIN_FILENO)) return false;
    if(tcgetattr(STDIN_FILENO, orig) != 0) return false;

    struct termios raw = *orig;

    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;

    return tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
}

static void restore_key_mode(const struct termios *orig){
    tcsetattr(STDIN_FILENO, TCSANOW, orig);
}

static struct timespec make_deadline(time_t sec, long nsec){
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += sec;
    t.tv_nsec += nsec;
    while(t.tv_nsec >= 1000000000L){
        t.tv_sec++;
        t.tv_nsec -= 1000000000L;
    }
    return t;
}

typedef struct Packet {
    time_t timestamp;
    pid_t station_pid;
    float temperature;
    float humidity;
    bool is_red;
} Packet;

typedef struct MTXCV{
    pthread_mutex_t mtx;
    pthread_cond_t cv;
    bool busy;
} MTXCV;

#define PACKET_COUNT 50

typedef struct Memory {
    size_t head;
    size_t tail;
    pthread_mutex_t access;

    Packet packets[PACKET_COUNT];
    MTXCV buffer_access[PACKET_COUNT];

    MTXCV file_access;
    int file_fd;

    atomic_bool running;
} Memory;

Memory* memory;

#define PROD_SLEEP 500

#define PROD_NAMES_LIST_LEN 15
const char*const random_prod_names[] = {"Vesper-09", "Kestrel Mk. IV", "Silo-77", "Cinder-3", "Lattice-12", "Echo-Still", "Half-Wake", "Drift", "Mote", "Tether", "Oren-Null", "Sable", "Marrow", "Bram", "Lumen"};

void prod(uint id){
    srand(getpid());
    const char* name = random_prod_names[rand() % PROD_NAMES_LIST_LEN];
    while(atomic_load_explicit(&memory->running, memory_order_relaxed)){
        usleep((PROD_SLEEP + rand() % 1000) * 1000);

        Packet new_packet = {time(NULL), getpid(), (float)(rand() % 4000 - 1000) / 100.0f, (float)(rand() % 6500 + 2500) / 100.0f, false};

        pthread_mutex_lock(&memory->access);

        if(memory->head == PACKET_COUNT - 1){
            memory->head = 0;
        }else{
            memory->head++;
        }
        size_t current = memory->head;

        pthread_mutex_unlock(&memory->access);

        // VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE 

        pthread_mutex_lock(&memory->buffer_access[current].mtx);
        int e = 0;
        while(memory->buffer_access[current].busy || !memory->packets[current].is_red){
            struct timespec deadline = make_deadline(5, 0);
            e = pthread_cond_timedwait(&memory->buffer_access[current].cv, &memory->buffer_access[current].mtx, &deadline);
            if(e == ETIMEDOUT){
                pthread_mutex_unlock(&memory->buffer_access[current].mtx);
                fprintf(stderr, "TIMEDOUT waiting to acquire lock on packet buffer. Maybe you run too many producers?\n");
                goto shutdown_prod;
            }
        }
        
        memory->buffer_access[current].busy = true;
        pthread_mutex_unlock(&memory->buffer_access[current].mtx);
        memory->packets[current] = new_packet;
        pthread_mutex_lock(&memory->buffer_access[current].mtx);
        memory->buffer_access[current].busy = false;
        pthread_cond_signal(&memory->buffer_access[current].cv);
        pthread_mutex_unlock(&memory->buffer_access[current].mtx);

        // VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE 

        pthread_mutex_lock(&memory->file_access.mtx);
        while(memory->file_access.busy){
            pthread_cond_wait(&memory->file_access.cv, &memory->file_access.mtx);
        }
        memory->file_access.busy = true;

        char temp_buf[1024] = {0};
        snprintf(temp_buf, 1023, "[PROD ID:%u] %s has registered: {time: %ld, temp: %.2f, hum:%.2f%%}\n", id, name, new_packet.timestamp, new_packet.temperature, new_packet.humidity);
        fprintf(stdout, "%s", temp_buf);
        write(memory->file_fd, temp_buf, strlen(temp_buf));

        memory->file_access.busy = false;
        pthread_cond_signal(&memory->file_access.cv);
        pthread_mutex_unlock(&memory->file_access.mtx);
    }

shutdown_prod:

    pthread_mutex_lock(&memory->file_access.mtx);
    while(memory->file_access.busy){
        pthread_cond_wait(&memory->file_access.cv, &memory->file_access.mtx);
    }
    memory->file_access.busy = true;

    char temp_buf[1024] = {0};
    snprintf(temp_buf, 1023, "[PROD ID:%u] %s is suspending it's operation\n", id, name);
    fprintf(stdout, "%s", temp_buf);
    write(memory->file_fd, temp_buf, strlen(temp_buf));

    memory->file_access.busy = false;
    pthread_mutex_unlock(&memory->file_access.mtx);
    exit(0);
}

#define CONS_SLEEP 500

#define CONS_NAMES_LIST_LEN 15
const char*const random_cons_names[] = { "Sweep-1", "BrewBot", "Tidy", "MowMate", "Chime", "Pantry-2", "Hearth", "Dusty", "Sip", "Nest-04", "Blink", "Crumb", "Tuck", "Nudge", "Soothe"};

void cons(uint id){
    srand(getpid());
    const char* name = random_cons_names[rand() % CONS_NAMES_LIST_LEN];
    for(;;){
        usleep((CONS_SLEEP + rand() % 1000) * 1000);

        Packet packet = {0};

        pthread_mutex_lock(&memory->access);

        if(memory->tail == PACKET_COUNT - 1){
            memory->tail = 0;
        }else{
            memory->tail++;
        }
        size_t current = memory->tail;

        pthread_mutex_unlock(&memory->access);
        // VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE 
        pthread_mutex_lock(&memory->buffer_access[current].mtx);
        if(!atomic_load_explicit(&memory->running, memory_order_relaxed)){
            if(memory->packets[current].is_red){
                goto shutdown_cons;
            }
        }
        int e = 0;
        while(memory->buffer_access[current].busy || memory->packets[current].is_red){
            struct timespec deadline = make_deadline(5, 0);
            e = pthread_cond_timedwait(&memory->buffer_access[current].cv, &memory->buffer_access[current].mtx, &deadline);
            if(e == ETIMEDOUT){
                pthread_mutex_unlock(&memory->buffer_access[current].mtx);
                fprintf(stderr, "TIMEDOUT waiting to acquire lock on packet buffer. Maybe you run too many consumers?\n");
                goto shutdown_cons;
            }
        }

        memory->buffer_access[current].busy = true;
        pthread_mutex_unlock(&memory->buffer_access[current].mtx);

        packet = memory->packets[current];
        memory->packets[current].is_red = true;

        pthread_mutex_lock(&memory->buffer_access[current].mtx);
        memory->buffer_access[current].busy = false;
        pthread_cond_signal(&memory->buffer_access[current].cv);
        pthread_mutex_unlock(&memory->buffer_access[current].mtx);
        // VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE VISUAL LINE 
        pthread_mutex_lock(&memory->file_access.mtx);
        while(memory->file_access.busy){
            pthread_cond_wait(&memory->file_access.cv, &memory->file_access.mtx);
        }
        memory->file_access.busy = true;

        char temp_buf[1024] = {0};
        snprintf(temp_buf, 1023, "[CONS ID:%u] %s has red: {time: %ld, temp: %.2f, hum:%.2f%%}\n", id, name, packet.timestamp, packet.temperature, packet.humidity);
        fprintf(stdout, "%s", temp_buf);
        write(memory->file_fd, temp_buf, strlen(temp_buf));

        memory->file_access.busy = false;
        pthread_cond_signal(&memory->file_access.cv);
        pthread_mutex_unlock(&memory->file_access.mtx);
    }

shutdown_cons:

    pthread_mutex_lock(&memory->file_access.mtx);
    while(memory->file_access.busy){
        pthread_cond_wait(&memory->file_access.cv, &memory->file_access.mtx);
    }
    memory->file_access.busy = true;

    char temp_buf[1024] = {0};
    snprintf(temp_buf, 1023, "[CONS ID:%u] %s is suspending it's operation\n", id, name);
    fprintf(stdout, "%s", temp_buf);
    write(memory->file_fd, temp_buf, strlen(temp_buf));

    memory->file_access.busy = false;
    pthread_mutex_unlock(&memory->file_access.mtx);
    exit(0);
}

int main(int argc, char** argv){

    struct termios orig;

    int prods = 0;
    int conss = 0;

    if(argc != 3){
        fprintf(stderr, "Wrong count of arguments\n");
        return 1;
    }

    prods = atoi(argv[1]);
    conss = atoi(argv[2]);
    if(prods < 0){
        fprintf(stderr, "Bad producents number argument |%s|\n", argv[1]);
        exit(1);
    }
    if(conss < 0){
        fprintf(stderr, "Bad consumers number argument |%s|\n", argv[2]);
        exit(1);
    }

    #define SHARED_NAME "weather"
    int shared_fd = shm_open(SHARED_NAME, O_CREAT | O_RDWR, 0666);
    ftruncate(shared_fd, sizeof(Memory));
    memory = mmap(NULL, sizeof(Memory), PROT_WRITE | PROT_READ, MAP_SHARED, shared_fd, 0);
    if(memory == MAP_FAILED){
        perror("mmap");
        exit(0);
    }

    memory->head = 0;
    memory->tail = 0;
    pthread_mutexattr_t mattr;
    pthread_condattr_t cattr;
    pthread_mutexattr_init(&mattr);
    pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED);
    pthread_condattr_init(&cattr);
    pthread_condattr_setpshared(&cattr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&memory->access, &mattr);
    for(int i = 0; i < PACKET_COUNT; ++i){
        pthread_mutex_init(&memory->buffer_access[i].mtx, &mattr);
        pthread_cond_init(&memory->buffer_access[i].cv, &cattr);
        memory->packets[i] = (Packet){0};
        memory->packets[i].is_red = true;
    }
    pthread_mutex_init(&memory->file_access.mtx, &mattr);
    pthread_cond_init(&memory->file_access.cv, &cattr);
    pthread_mutexattr_destroy(&mattr);
    pthread_condattr_destroy(&cattr);
    atomic_init(&memory->running, true);

    memory->file_fd = open(FILE_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if(memory->file_fd < 0){
        perror("open");
        return 1;
    }

    pid_t prod_spawner = fork();
    if(prod_spawner < 0){
        perror("prod_spawner fail");
        return 1;
    }
    if(prod_spawner == 0){
        for(int i = 0; i < prods; ++i){
            pid_t new_prod = fork();
            if(new_prod < 0){
                perror("new_prod fail");
                return 1;
            }
            if(new_prod == 0){
                prod(i);
            }
        }

        while(wait(NULL) > 0);

        return 0;
    }

    pid_t cons_spawner = fork();
    if(cons_spawner < 0){
        perror("cons_spawner fail");
        return 1;
    }
    if(cons_spawner == 0){
        for(int i = 0; i < conss; ++i){
            pid_t new_cons = fork();
            if(new_cons < 0){
                perror("new_cons fail");
                return 1;
            }
            if(new_cons == 0){
                cons(i);
            }
        }

        while(wait(NULL) > 0);

        return 0;
    }
    char ch = '\0';
    bool raw_enabled = enable_raw_key_mode(&orig);
    for(;;){
        if(read(STDIN_FILENO, &ch, 1) < 0){
            printf("\nStopping...\n\n");
            atomic_store(&memory->running, false);
            break;
        }
        if(ch == 'q'){
            printf("\nStopping...\n\n");
            atomic_store(&memory->running, false);
            break;
        }
    }
    if(raw_enabled){
        restore_key_mode(&orig);
    }

    while(wait(NULL) > 0);

    close(memory->file_fd);
    munmap(memory, sizeof(Memory));
    shm_unlink(SHARED_NAME);
    return 0;
}