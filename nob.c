#define NOB_IMPLEMENTATION
#include "nob.h"
#define FLAG_IMPLEMENTATION
#include "flag.h"
#include <sys/mman.h>

#define BUILD_FOLDER "build"
#define BUILD_LIBS "-lm"
#define INCLUDE_PATH "/home/mppl/Projects/deps/built/include"
#define LIB_PATH "/home/mppl/Projects/deps/built/lib"

#define PROGRAM_SRC "src"

static void usage(void)
{
    fprintf(stderr, "Usage: %s [<FLAGS>] [--] [<program args>]\n", flag_program_name());
    fprintf(stderr, "FLAGS:\n");
    flag_print_options(stderr);
}

typedef struct Config {
    char* data;
    char* filename;
    size_t section;
    bool help;
    bool compile_only;
    size_t program_id;
    size_t program_id_range;
    bool name_only;
    bool config_only;
} Config;

static Config config = {NULL, NULL, 0, false, false, 0, 0, false, false};

static void config_fallback(){
    config.data = malloc(5 * sizeof(char));
    memcpy(config.data, "main", 5);
    config.filename = config.data;
}

static bool load_config(){
    bool config_change = false;

    int conf_fd = open("config.conf", O_RDONLY);
    if(conf_fd < 0){
        nob_log(NOB_ERROR, "Could not open `config.conf`! Loading default value `main`");
        return true;
    }

    int conf_sz = (int)lseek(conf_fd, 0L, SEEK_END);
    lseek(conf_fd, 0, SEEK_SET);

    void* data = mmap(NULL, conf_sz, PROT_READ, MAP_SHARED, conf_fd, 0);
    if(data == MAP_FAILED){
        fprintf(stderr, "mmap\n");
        close(conf_fd);
        return false;
    }

    config.data = malloc((conf_sz + 1) * sizeof(char));
    if(config.data == NULL){
        fprintf(stderr, "malloc");
        close(conf_fd);
        return false;
    }

    memcpy(config.data, data, conf_sz);
    config.data[conf_sz] = '\0';
    if(munmap(data, conf_sz)){
        perror("munmap");
        close(conf_fd);
        exit(1);
    }
    close(conf_fd);

    int i = 0;
    for(;i < conf_sz; i++){
        if(config.data[i] == ':'){
            config.data[i] = '\0';
            if(config.filename == NULL){
                config.filename = config.data;
            }else{
                config_change = true;
            }
            break;
        }
    }
    i++;
    if(config.section == 0){
        int j = i;
        for(;j < conf_sz; j++){
            if(config.data[j] == ':'){
                config.data[j] = '\0';
                config.section = atol(&config.data[i]);
                break;
            }
        }
    }else{
        config_change = true;
    }

    nob_log(NOB_INFO, "...\nLoaded Config:\nfilename: `%s`\nsection: `%d`", config.filename, config.section);

    if(config_change){
        nob_log(NOB_INFO, "Found changes in config, saving...");
    }
    conf_fd = open("config.conf", O_WRONLY);
    if(conf_fd < 0){
        nob_log(NOB_WARNING, "Could not open `config.conf` for saving!");
        return true;
    }
    if(config.filename != NULL && strlen(config.filename) != 0){ write(conf_fd, config.filename, strlen(config.filename)); }
    else {write(conf_fd, "main", 4);}
        
    write(conf_fd, ":", 1);
    char temp_buf[20] = {0};
    int written = snprintf(temp_buf, sizeof(temp_buf), "%zu", config.section);
    if(written < 0){
        write(conf_fd, "0", 1);
    }else{
        write(conf_fd, temp_buf, written);
    }
    write(conf_fd, ":", 1);
    
    return true;
}

int main(int argc, char** argv){

    printf("\n");
    
    NOB_GO_REBUILD_URSELF(argc, argv);

    flag_bool_var(&config.help, "help", false, "Shows this help");
    flag_bool_var(&config.compile_only, "compile-only", false, "Just compile");
    flag_size_var(&config.program_id, "id", 0, "Choose file_id of {base_filename}{file_id}.c to compile");
    flag_size_var(&config.program_id_range, "range", 1, "Range of files to compile from {id} to {id + range}.");
    flag_str_var(&config.filename, "name", NULL, "Set base_filename of {base_filename}{file_id}.c to compile");
    flag_bool_var(&config.name_only, "name-only", false, "Compile one file with name as {base_filename}.c");
    flag_bool_var(&config.config_only, "config-only", false, "Just set base_filename in config");
    flag_size_var(&config.section, "section", 0, "Just set base_filename in config");

    if(!flag_parse(argc, argv)){
        usage();
        flag_print_error(stderr);
        return 1;
    }

    if(!load_config()){
        nob_log(NOB_ERROR, "Failed to load config! loading fallback...");
        config_fallback();
    }

    if(config.help){
        usage();
        return 0;
    }

    if(config.config_only) return 0;

    if(!nob_mkdir_if_not_exists(BUILD_FOLDER)) return 1;
    Nob_Cmd cmd = {0};
    Nob_Procs procs = {0};
    
    char* program_src = NULL;
    char* build_path = NULL;
    if(!nob_mkdir_if_not_exists(nob_temp_sprintf(BUILD_FOLDER"/section%zu", config.section))) return 1;
    for(int i = 0; i < config.program_id_range; ++i){
        program_src = config.name_only ? 
            nob_temp_sprintf(PROGRAM_SRC"/section%zu/%s.c", config.section, config.filename) :
            nob_temp_sprintf(PROGRAM_SRC"/section%zu/%s%zu.c", config.section, config.filename, config.program_id + i);
        
        build_path = config.name_only ? 
            nob_temp_sprintf(BUILD_FOLDER"/section%zu/%s", config.section, config.filename) :
            nob_temp_sprintf(BUILD_FOLDER"/section%zu/%s%zu", config.section, config.filename, config.program_id + i);

        if(access(program_src, F_OK)){
            nob_log(NOB_ERROR, "Could not find `%s` to compile! skipping...", program_src);
            continue;
        }

        nob_cmd_append(&cmd, "cc", "-Wextra", "-o", build_path, "-I="INCLUDE_PATH, "-L="LIB_PATH, BUILD_LIBS, program_src);

        Nob_Proc proc = nob_cmd_run_async_and_reset(&cmd);
        if(proc == NOB_INVALID_PROC) nob_log(NOB_ERROR, "Failed to compile the file");
        nob_da_append(&procs, proc);
    }

    if(!nob_procs_wait(procs)) return 1;

    return 0;
}