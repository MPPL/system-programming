#include <sys/stat.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

#define BUFSTEP 1024
static size_t buf_sz = 0;
#define STRLAL(X) X, sizeof(X)-1

typedef struct{
    char* bytes;
    size_t lenght;
} Str;

void trimLeft(Str* str, size_t trim){
    if(str->lenght < trim){
        trim = str->lenght;
    }
    memmove(str->bytes, str->bytes + trim, str->lenght - trim);
    str->lenght -= trim;
}

void catStr(Str* str, char* text, size_t lenght){
    str->bytes = realloc(str->bytes, (str->lenght+lenght) * sizeof(char));
    strncat(str->bytes+str->lenght, text, lenght);
    str->lenght += lenght;
}

char* cstrStr(Str* str){
    char* ret = malloc((str->lenght+1) * sizeof(char));
    memcpy(ret, str->bytes, str->lenght * sizeof(char));
    ret[str->lenght] = '\0';
    return ret;
}

size_t strcspnStr(Str* str, const char* text){
    char* temp = cstrStr(str);
    size_t ret = strcspn(temp, text);
    free(temp);
    return ret;
}

size_t strcspnTrimStr(Str* str, const char* text){
    size_t ret = strcspnStr(str, text);
    if(ret == str->lenght - strlen(text) + 1){
      return -1;
    }
    trimLeft(str, ret + strlen(text));
    return ret;
}

Str sepLineStr(Str* str){
    size_t n = strcspnStr(str, "\n")+1;
    char* data = malloc(n * sizeof(char));
    memcpy(data, str->bytes, n * sizeof(char));
    return (Str){data, n};
}

void upperStr(Str* str){
    for(size_t i = 0; i < str->lenght; ++i){
        char c = str->bytes[i];
        if(c < 123 && c > 96){
            c -= 32;
        }
        str->bytes[i] = c;
    }
}

Str copyStr(Str* str){
    Str ret = (Str){
        malloc(str->lenght * sizeof(char)),
        str->lenght,
    };
    memcpy(ret.bytes, str->bytes, ret.lenght);
    return ret;
}

void nextLineStr(Str* str){
    trimLeft(str, strcspnStr(str, "\n")+1);
}

void printStr(Str* str){
    char* temp = cstrStr(str);
    printf(temp);
    free(temp);
}

int writeStr(Str* str, int fd){
    char* temp = cstrStr(str);
    int wn = write(fd, temp, str->lenght);
    free(temp);
    return wn;
}

char digitTrimStr(Str* str){
    char ret = 0;
    for(size_t i = 0; i < str->lenght; i++){
        char c = str->bytes[i];
        if(c < 58 && c > 47){
            trimLeft(str, i+1);
            ret = c;
            break;
        }
    }
    return ret;
}

void catCharStr(Str* str, char c){
    str->bytes = realloc(str->bytes, (str->lenght+1) * sizeof(char));
    str->bytes[str->lenght] = c;
    str->lenght++;
}

void catIntStr(Str* str, unsigned int i){
    size_t n = (size_t)((ceil(log10(i))));
    str->bytes = realloc(str->bytes, (str->lenght+n) * sizeof(char));
    sprintf(str->bytes+str->lenght, "%d", i);
    str->lenght += n;
}

void freeStr(Str* str){
    free(str->bytes);
    str->bytes = NULL;
    str->lenght = 0;
}

static int fileDescriptor1 = 0;
static int fileDescriptor2 = 0;

void terminate(const char* text){
  fprintf(stderr, text);
  exit(EXIT_FAILURE);
}

int main (int argc, char *argv[]){

    char eof_ch[2] = {0,0};
    char* temp = NULL;
    ssize_t nread = 0;
    ssize_t nwrite = 0;

    if(argc != 3){
        printf("Usage: %s arg1 arg2\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    fileDescriptor1 = open("tmp.txt", O_RDONLY);
    if(fileDescriptor1 == -1){
        fprintf(stderr, "Could not open tmp.txt\n"); 
        exit(EXIT_FAILURE);
    }

    if(access(argv[1], W_OK) == -1){
        fprintf(stderr, "No write permission for `%s`\n", argv[1]);
        exit(EXIT_FAILURE);
    }

    mode_t old_umask = umask(0);
    fileDescriptor2 = open(argv[1], O_WRONLY|O_CREAT|O_TRUNC, 0666);
    umask(old_umask);
    if(fileDescriptor2 == -1){
        fprintf(stderr, "Could not open `%s`\n", argv[1]); 
        exit(EXIT_FAILURE);
    }

    do{
        lseek(fileDescriptor1, 0, SEEK_SET);
        buf_sz += BUFSTEP;
        temp = realloc(temp, buf_sz);
        nread = read(fileDescriptor1, temp, buf_sz);
        if(nread == -1){terminate("Could not read tmp.txt\n");}
    }while(read(fileDescriptor1, &eof_ch, 1) != 0);

    Str buf = (Str){NULL,0};
    catStr(&buf, temp, nread);
    free(temp);

typedef struct{
    Str* data;
    size_t count;
} Lines;
    Lines tmpLines = (Lines){NULL, 0};
    
    Str lbuf = copyStr(&buf);
    Str tempStr;
    while(1){
        tempStr = sepLineStr(&lbuf);
        if(tempStr.lenght == 1){
            freeStr(&tempStr);
            break;
        }
        trimLeft(&lbuf, tempStr.lenght);
        tmpLines.count++;
        tmpLines.data = realloc(tmpLines.data, sizeof(Str)*tmpLines.count);
        tmpLines.data[tmpLines.count-1] = copyStr(&tempStr);
        freeStr(&tempStr);
    }

    write(fileDescriptor2, STRLAL("zadanie 1:\n"));

    printStr(&tmpLines.data[2]);
    writeStr(&tmpLines.data[2], fileDescriptor2);
    printStr(&tmpLines.data[4]);
    writeStr(&tmpLines.data[4], fileDescriptor2);
    printStr(&tmpLines.data[8]);
    writeStr(&tmpLines.data[8], fileDescriptor2);

    write(fileDescriptor2, STRLAL("zadanie 2:\n"));

    tempStr = copyStr(&tmpLines.data[1]);
    upperStr(&tempStr);
    writeStr(&tempStr, fileDescriptor2);
    freeStr(&tempStr);
    tempStr = copyStr(&tmpLines.data[3]);
    upperStr(&tempStr);
    writeStr(&tempStr, fileDescriptor2);
    freeStr(&tempStr);
    tempStr = copyStr(&tmpLines.data[6]);
    upperStr(&tempStr);
    writeStr(&tempStr, fileDescriptor2);
    freeStr(&tempStr);

    write(fileDescriptor2, STRLAL("zadanie 3:\n"));

    freeStr(&lbuf);
    lbuf = copyStr(&buf);
    while(1){
        char c = digitTrimStr(&lbuf);
        if(c == 0){
          break;
        }
        catCharStr(&tempStr, c);
    }
    catCharStr(&tempStr, '\n');
    writeStr(&tempStr, fileDescriptor2);


    write(fileDescriptor2, STRLAL("zadanie 4:\n"));
    freeStr(&tempStr);
    freeStr(&lbuf);
    lbuf = copyStr(&buf);
    int n = 0;
    while(1){
        int m = (int)strcspnTrimStr(&lbuf, argv[2]);
        if(m == -1){
          break;
        }
        n += m;
        catIntStr(&tempStr,n++);
        catCharStr(&tempStr, ' ');
    }

    writeStr(&tempStr, fileDescriptor2);

    freeStr(&buf);
    freeStr(&lbuf);
    freeStr(&tempStr);
    for(size_t i = 0; i < tmpLines.count; ++i){
        freeStr(&tmpLines.data[i]);
    }
    
    struct stat st;
    if(fstat(fileDescriptor2, &st) == -1){
        terminate("fstat failed to execute\n");
    }
    printf("File size: %ld bytes\n", st.st_size);
    chmod(argv[1], 0600);
    
    close(fileDescriptor1);
    close(fileDescriptor2);
    exit(EXIT_SUCCESS);
}
