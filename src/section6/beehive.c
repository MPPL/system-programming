#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/shm.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>

#define FILE_LOG "log.txt"

typedef struct Memory {
    uint honey;
    pthread_mutex_t access;
    int file_fd;
} Memory;

Memory* memory;

#define BEE_VISITS 100
#define BEE_VISITS_MIN 3
#define BEE_HONEY 10
#define BEE_SLEEP 100

#define BEE_NAMES_LIST_LEN 13
const char*const random_bee_names[] = {"Barry", "Barnaby", "Beatrice", "Bumble", "Clover", "Buzz", "Pip", "Nectarine", "Zipp", "Pollen", "Balthazar", "Dandelion", "Daisy"}; 


void bee(uint id){
    srand(getpid());
    uint honey_tracked = 0;
    uint visits = BEE_VISITS_MIN + rand() % (BEE_VISITS - BEE_VISITS_MIN);
    const char* name = random_bee_names[rand() % BEE_NAMES_LIST_LEN];
    for(uint i = 0; i < visits; ++i){
        pthread_mutex_lock(&memory->access);
        uint temp_honey = rand() % BEE_HONEY;
        memory->honey += temp_honey;
        honey_tracked += temp_honey;
        char temp_buf[1024] = {0};
        snprintf(temp_buf, 1023, "[BEE ID:%u] %s the bee brought %ug of honey totaling to %ug of honey in their life. There are currently %ug of honey on the hive.\n", id, name, temp_honey, honey_tracked, memory->honey);
        fprintf(stdout, "%s", temp_buf);
        write(memory->file_fd, temp_buf, strlen(temp_buf));
        pthread_mutex_unlock(&memory->access);
        sched_yield();
        usleep(BEE_SLEEP + rand() % 100 * 1000);
    }
    pthread_mutex_lock(&memory->access);
    char temp_buf[1024] = {0};
    snprintf(temp_buf, 1023, "[BEE ID:%u] %s the bee died after delivering %ug of honey.\n", id, name, honey_tracked);
    fprintf(stdout, "%s", temp_buf);
    write(memory->file_fd, temp_buf, strlen(temp_buf));
    pthread_mutex_unlock(&memory->access);
    exit(0);
}

#define BEAR_VISITS 10
#define BEAR_VISITS_MIN 3
#define BEAR_HONEY 50
#define BEAR_SLEEP 1000

#define BEAR_NAMES_LIST_LEN 13
const char*const random_bear_names[] = {"Barnaby", "Arthur", "Winnie", "Kodiak", "Bram", "Ursula", "Paddington", "Gus", "Baloo", "Theodore", "Bjorn", "Rufus", "Clementine"};

void bear(uint id){
    srand(getpid());
    uint honey_tracked = 0;
    uint visits = BEAR_VISITS_MIN + rand() % (BEAR_VISITS - BEAR_VISITS_MIN);
    const char* name = random_bear_names[rand() % BEAR_NAMES_LIST_LEN];
    for(uint i = 0; i < visits; ++i){
        pthread_mutex_lock(&memory->access);
        uint temp_honey = rand() % BEAR_HONEY;
        if(temp_honey > memory->honey) temp_honey = memory->honey;
        memory->honey -= temp_honey;
        honey_tracked += temp_honey;
        char temp_buf[1024] = {0};
        snprintf(temp_buf, 1023, "[BEAR ID:%u] %s the bear ate %ug of honey totaling to %ug of honey in their life. There are currently %ug of honey on the beehive.\n", id, name, temp_honey, honey_tracked, memory->honey);
        fprintf(stdout, "%s", temp_buf);
        write(memory->file_fd, temp_buf, strlen(temp_buf));
        pthread_mutex_unlock(&memory->access);
        usleep(BEAR_SLEEP + rand() % 1000 * 1000);
    }
    pthread_mutex_lock(&memory->access);
    char temp_buf[1024] = {0};
    snprintf(temp_buf, 1023, "[BEAR ID:%u] %s the bear died after eating %ug of honey.\n", id, name, honey_tracked);
    fprintf(stdout, "%s", temp_buf);
    write(memory->file_fd, temp_buf, strlen(temp_buf));
    pthread_mutex_unlock(&memory->access);
    exit(0);
}

int main(int argc, char** argv){

    int bees = 0;
    int bears = 0;

    if(argc != 3){
        fprintf(stderr, "Wrong count of arguments\n");
        return 1;
    }

    bees = atoi(argv[1]);
    bears = atoi(argv[2]);
    if(bees < 0){
        fprintf(stderr, "Bad bees number argument |%s|\n", argv[1]);
        exit(1);
    }
    if(bears < 0){
        fprintf(stderr, "Bad bears number argument |%s|\n", argv[2]);
        exit(1);
    }

    #define SHARED_NAME "beehive"
    int shared_fd = shm_open(SHARED_NAME, O_CREAT | O_RDWR, 0666);
    ftruncate(shared_fd, sizeof(Memory));
    memory = mmap(NULL, sizeof(Memory), PROT_WRITE | PROT_READ, MAP_SHARED, shared_fd, 0);
    if(memory == MAP_FAILED){
        perror("mmap");
        exit(0);
    }

    memory->honey = 0;
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&memory->access, &attr);
    pthread_mutexattr_destroy(&attr);

    memory->file_fd = open(FILE_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if(memory->file_fd < 0){
        perror("open");
        return 1;
    }

    pid_t bee_spawner = fork();
    if(bee_spawner < 0){
        perror("bee_spawner fail");
        return 1;
    }
    if(bee_spawner == 0){
        for(int i = 0; i < bees; ++i){
            pid_t new_bee = fork();
            if(new_bee < 0){
                perror("new_bee fail");
                return 1;
            }
            if(new_bee == 0){
                bee(i);
            }
        }

        while(wait(NULL) > 0);

        return 0;
    }

    pid_t bear_spawner = fork();
    if(bear_spawner < 0){
        perror("bear_spawner fail");
        return 1;
    }
    if(bear_spawner == 0){
        for(int i = 0; i < bears; ++i){
            pid_t new_bear = fork();
            if(new_bear < 0){
                perror("new_bear fail");
                return 1;
            }
            if(new_bear == 0){
                bear(i);
            }
        }

        while(wait(NULL) > 0);

        return 0;
    }

    while(wait(NULL) > 0);

    close(memory->file_fd);
    munmap(memory, sizeof(Memory));
    shm_unlink(SHARED_NAME);
    return 0;
}