#define NOB_IMPLEMENTATION
#include "nob.h"
#define FLAG_IMPLEMENTATION
#include "flag.h"

#define BUILD_FOLDER "build"
#define LIB_FOLDER "libs"
#define INCLUDE_PATH "/home/mppl/Projects/deps/built/include"
#define LIB_PATH "/home/mppl/Projects/deps/built/lib"

#define PROGRAM_SRC "src"
#define PROGRAM_NAME "main"

#define LIB_SRC "src/lib"
#define LIB_TEMP "temp"
#define LIB_NAME "obgl"

static void usage(void)
{
    fprintf(stderr, "Usage: %s [<FLAGS>] [--] [<program args>]\n", flag_program_name());
    fprintf(stderr, "FLAGS:\n");
    flag_print_options(stderr);
}

int main(int argc, char** argv){
    
    NOB_GO_REBUILD_URSELF(argc, argv);

    int config = open("config.conf", O_RDONLY);
    char buf[256] = {0};
    if(config < 0){
        memcpy(buf, "main", 5);
        nob_log(NOB_ERROR, "Could not open `config.conf`! Loading default value `main`");
    }else{
        read(config, buf, 255);
    }
    close(config);
    config = 0;
    
    bool run = false;
    bool help = false;
    bool jrun = false;
    bool co = false;
    size_t prog = 0;
    char* name = NULL;
    size_t range = 0;
    bool jn = false;
    bool jconf = false;

    flag_bool_var(&run, "run", false, "Run program after compilation");
    flag_bool_var(&jrun, "Run", false, "Just run the program");
    flag_bool_var(&help, "help", false, "Shows this help");
    flag_bool_var(&co, "compile-only", false, "Just compile");
    flag_size_var(&prog, "id", 0, "Choose file_id of {base_filename}{file_id}.c to compile");
    flag_size_var(&range, "range", 1, "Range of files to compile from {id} to {id + range}.");
    flag_str_var(&name, "name", "", "Set base_filename of {base_filename}{file_id}.c to compile");
    flag_bool_var(&jn, "just-name", false, "Compile one file with name as {base_filename}.c");
    flag_bool_var(&jconf, "just-config", false, "Just set base_filename in config");
    

    if(!flag_parse(argc, argv)){
        usage();
        flag_print_error(stderr);
        return 1;
    }

    if(name[0] == '\0'){
        name = buf;
    }else if(strcmp(name, buf) != 0){
        config = open("config.conf", O_WRONLY);
        if(config != -1){
            int write_len = write(config, name, strlen(name));
            nob_log(NOB_INFO, "Changed `config.conf`, now it contains `%s`", name);
        }else{
            nob_log(NOB_ERROR, "Could not open `config.conf`! Not saving the new default value");
        }
        close(config);
        config = 0;
    }

    if(help){
        usage();
        return 0;
    }

    if(jconf){
        return 0;
    }

    if(!nob_mkdir_if_not_exists(BUILD_FOLDER)) return 1;
    Nob_Cmd cmd = {0};

    if(!jrun){

        if(!jn){
            for(size_t i = 0; i < range; ++i){
                char* program_src = nob_temp_sprintf(PROGRAM_SRC"/%s%zu.c", name, prog+i);

                if(access(program_src, F_OK)){
                    nob_log(NOB_ERROR, "Could not find `%s` to compile", program_src);
                }

                nob_cmd_append(&cmd, "cc", "-Wextra", "-o", nob_temp_sprintf(BUILD_FOLDER"/%s%zu", name, prog), "-I="INCLUDE_PATH, "-L="LIB_PATH, "-lm");
                nob_cmd_append(&cmd, program_src);
                if(!nob_cmd_run_async_and_reset(&cmd)){
                    nob_log(NOB_ERROR, "Failed to compile the file");
                }
            }
        }else{
            char* program_src = nob_temp_sprintf(PROGRAM_SRC"/%s.c", name);

            if(access(program_src, F_OK)){
                nob_log(NOB_ERROR, "Could not find `%s` to compile", program_src);
            }

            nob_cmd_append(&cmd, "cc", "-Wextra", "-o", nob_temp_sprintf(BUILD_FOLDER"/%s", name), "-I="INCLUDE_PATH, "-L="LIB_PATH, "-lm");
            nob_cmd_append(&cmd, program_src);
            if(!nob_cmd_run_async_and_reset(&cmd)){
                nob_log(NOB_ERROR, "Failed to compile the file");
            }
        }
    }
    if((run || jrun) && (range == 1)){
        if(!jn){
            nob_cmd_append(&cmd, nob_temp_sprintf("./"BUILD_FOLDER"/%s%zu", name, prog));
        }else{
            nob_cmd_append(&cmd, nob_temp_sprintf("./"BUILD_FOLDER"/%s", name));
        }
            if(!nob_cmd_run(&cmd)){
                nob_log(ERROR, "Program finished with error or running it failed!");
                return 1;
            }
    }

    return 0;
}