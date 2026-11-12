#define NOB_IMPLEMENTATION
#include "nob.h"
#define FLAG_IMPLEMENTATION
#include "flag.h"

#define BUILD_FOLDER "build"
#define LIB_FOLDER "libs"
#define INCLUDE_PATH "/home/mppl/Projects/deps/built/include"
#define LIB_PATH "/home/mppl/Projects/deps/built/lib"

#define PROGRAM_SRC "src/program"
#define PROGRAM_NAME "main6"

#define LIB_SRC "src/lib"
#define LIB_TEMP "temp"
#define LIB_NAME "obgl"

static bool add_source(Nob_Walk_Entry entry){
    if(entry.type != NOB_FILE_REGULAR){
        return true;
    }

    if(strcmp(nob_temp_file_ext(entry.path), ".c") == 0){
        Nob_Cmd* cmd = entry.data;
        nob_cmd_append(cmd, nob_temp_strdup(entry.path));
    }

    return true;
}

static bool combine_lib(Nob_Walk_Entry entry){
    if(entry.type != NOB_FILE_REGULAR){
        return true;
    }

    if(strcmp(nob_temp_file_ext(entry.path), ".o") == 0){
        Nob_Cmd* cmd = entry.data;
        nob_cmd_append(cmd, nob_temp_strdup(entry.path));
    }

    return true;
}

static bool compile_lib_files(Nob_Walk_Entry entry){
    if(entry.type != NOB_FILE_REGULAR){
        return true;
    }

    nob_log(INFO, "lib compile path: %s", entry.path);

    if(strcmp(nob_temp_file_ext(entry.path), ".c") == 0){
        Nob_Cmd cmd = {0};
        nob_cmd_append(&cmd, "cc", "-c", nob_temp_strdup(entry.path), "-o", nob_temp_sprintf(LIB_TEMP"/%s.o", nob_temp_file_name(entry.path)));
        if(!nob_cmd_run_async(cmd)) return false;
    }

    return true;
}

static bool compile_program(Nob_Walk_Entry entry){
    if(entry.type != NOB_FILE_REGULAR){
        return true;
    }

    if(strcmp(nob_temp_file_ext(entry.path), ".c") == 0){
        Nob_Cmd* cmd = entry.data;
        nob_cmd_append(cmd, nob_temp_strdup(entry.path));
    }

    return true;
}

static void usage(void)
{
    fprintf(stderr, "Usage: %s [<FLAGS>] [--] [<program args>]\n", flag_program_name());
    fprintf(stderr, "FLAGS:\n");
    flag_print_options(stderr);
}

int main(int argc, char** argv){
    
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool run = false;
    bool help = false;
    bool lib = false;
    bool prog = false;
    bool jrun = false;

    flag_bool_var(&run, "run", false, "Run program after compilation");
    flag_bool_var(&jrun, "Run", false, "Just run the compiled program");
    flag_bool_var(&help, "help", false, "Shows this help");
    flag_bool_var(&lib, "lib", false, "Compile just the library (won't run program afterwards)");
    flag_bool_var(&prog, "prog", false, "Compile just the program");

    if(!flag_parse(argc, argv)){
        usage();
        flag_print_error(stderr);
        return 1;
    }

    if(help){
        usage();
        return 0;
    }

    if(!nob_mkdir_if_not_exists(BUILD_FOLDER)) return 1;
    if(!nob_mkdir_if_not_exists(LIB_FOLDER)) return 1;
    if(!nob_mkdir_if_not_exists(LIB_FOLDER"/include")) return 1;
    if(!nob_mkdir_if_not_exists(LIB_TEMP)) return 1;
    Nob_Cmd cmd = {0};

    /*if(!prog && !jrun){
        if(!nob_walk_dir(LIB_SRC, compile_lib_files, NULL)) return 1;
        nob_cmd_append(&cmd, "ar", "rcs", LIB_FOLDER"/"LIB_NAME".a");
        if(!nob_walk_dir(LIB_TEMP, combine_lib, &cmd)) return 1;
        if(!nob_cmd_run(&cmd)) return 1;
        nob_cmd_append(&cmd, "cp", LIB_SRC"/"LIB_NAME".h", LIB_FOLDER"/include/"LIB_NAME".h");
        if(!nob_cmd_run(&cmd)) return 1;
    }*/
    if(!lib && !jrun){
        nob_cmd_append(&cmd, "cc", "-Wextra", "-o", BUILD_FOLDER"/"PROGRAM_NAME, "-I="INCLUDE_PATH, "-L="LIB_PATH, "-lm");
        if(!nob_walk_dir(PROGRAM_SRC, compile_program, &cmd)) return 1;
        //nob_cmd_append(&cmd, LIB_FOLDER"/"LIB_NAME".a");
        if(!nob_cmd_run(&cmd)) return 1;
    }
    if((run && !lib) || jrun){
        nob_cmd_append(&cmd, "./"BUILD_FOLDER"/"PROGRAM_NAME);
        if(!nob_cmd_run(&cmd)){
            nob_log(ERROR, "Program finished with error or running it failed!");
            return 1;
        }
    }

    return 0;
}