#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>
#include <ctype.h>

void wr_str(int fd, const char *s) {
    write(fd, s, strlen(s));
}

int main(int argc, char *argv[]) {
    // 1. Check command-line arguments
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <outfile> <pattern>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // 2. Check if tmp.txt exists and is readable
    if (access("tmp.txt", F_OK | R_OK) != 0) {
        perror("Error accessing tmp.txt");
        exit(EXIT_FAILURE);
    }

    // 3. Check and open output file
    int fd_out;
    if (access(argv[1], F_OK) == 0) {
        if (access(argv[1], W_OK) != 0) {
            perror("Write permission denied");
            exit(EXIT_FAILURE);
        }
        fd_out = open(argv[1], O_WRONLY | O_TRUNC);
    } else {
        umask(0);
        fd_out = open(argv[1], O_WRONLY | O_CREAT | O_EXCL, 0666);
    }
    if (fd_out == -1) {
        perror("Error opening output file");
        exit(EXIT_FAILURE);
    }

    int fd_in = open("tmp.txt", O_RDONLY);
    if (fd_in == -1) {
        perror("Error opening tmp.txt");
        close(fd_out);
        exit(EXIT_FAILURE);
    }

    // Read lines from tmp.txt
    char lines[1024][1024];
    int line_cnt = 1, col = 0;
    char c;
    while (read(fd_in, &c, 1) > 0) {
        if (c == '\n') {
            lines[line_cnt++][col] = '\0';
            col = 0;
        } else if (col < 1023) {
            lines[line_cnt][col++] = c;
        }
    }
    if (col > 0) lines[line_cnt][col] = '\0';
    else line_cnt--;

    // 4. Task 1: lines 3, 5, 9 to screen and file
    wr_str(fd_out, "zadanie 1:\n");
    int t1[] = {3, 5, 9};
    for (int i = 0; i < 3; i++) {
        if (t1[i] <= line_cnt) {
            wr_str(fd_out, lines[t1[i]]);
            wr_str(fd_out, "\n");
            write(1, lines[t1[i]], strlen(lines[t1[i]]));
            write(1, "\n", 1);
        }
    }

    // 5. Task 2: lines 2, 4, 7 uppercase to file
    wr_str(fd_out, "zadanie 2:\n");
    int t2[] = {2, 4, 7};
    for (int i = 0; i < 3; i++) {
        if (t2[i] <= line_cnt) {
            char u[1024];
            int j = 0;
            for (; lines[t2[i]][j]; j++) u[j] = toupper((unsigned char)lines[t2[i]][j]);
            u[j] = '\0';
            wr_str(fd_out, u);
            wr_str(fd_out, "\n");
        }
    }

    // 6. Task 3: copy all digits to file
    wr_str(fd_out, "zadanie 3:\n");
    lseek(fd_in, 0, SEEK_SET);
    while (read(fd_in, &c, 1) > 0) {
        if (isdigit((unsigned char)c)) write(fd_out, &c, 1);
    }
    wr_str(fd_out, "\n");

    // 7. Task 4: pattern match positions to file
    wr_str(fd_out, "zadanie 4:\n");
    lseek(fd_in, 0, SEEK_SET);
    char buf[65536];
    ssize_t bytes = read(fd_in, buf, sizeof(buf) - 1);
    if (bytes >= 0) {
        buf[bytes] = '\0';
        int plen = strlen(argv[2]);
        if (plen > 0) {
            for (int i = 0; i <= bytes - plen; i++) {
                if (strncmp(&buf[i], argv[2], plen) == 0) {
                    char pos[32];
                    snprintf(pos, sizeof(pos), "%d ", i);
                    wr_str(fd_out, pos);
                }
            }
        }
    }
    wr_str(fd_out, "\n");

    // 8. Print file size
    struct stat st;
    if (stat(argv[1], &st) == 0) printf("Size: %ld bytes\n", (long)st.st_size);

    // 9. Change file permissions to 0600
    chmod(argv[1], 0600);

    // 10. Close files
    close(fd_in);
    close(fd_out);

    return 0;
}