#include <kernel/types.h>
#include <kernel/stat.h>
#include <user/user.h>
#include <kernel/fcntl.h>
#include <stddef.h>

char buf[512];

void
sixfive(int fd, char *s) {
    int n;
    int len_num = 0;
    char numbuf[64];

    while ((n = read(fd, buf, sizeof buf)) > 0) {
        memset(numbuf, 0, sizeof(numbuf));
        len_num = 0;
        for (int i = 0; i < n; i++) {
            // if this is not a character or a separator, reset, then ignore
            if (!strchr(" -\r\t\n./,0123456789", buf[i])) {
                memset(numbuf, 0, sizeof(numbuf));
                len_num = 0;
                continue;
            }
            // if i'm on a number, record that i am, and increment the number of digits this number has
            if (strchr("0123456789", buf[i])) {
                numbuf[len_num++] = buf[i];
            }
            // if i've reached a separator, take the number i've seen if any
            if (strchr(" -\r\t\n./,", buf[i])) {
                if (len_num == 0) continue;
                numbuf[len_num] = '\0'; // mark null to encapsulate number
                int num = atoi(numbuf);
                if (num != 0 && (num % 6 == 0 || num % 5 == 0)) {
                    fprintf(1, "%d\n", num);
                }

                // clear numbuf and reset len_num
                memset(numbuf, 0, sizeof(numbuf));
                len_num = 0;
            }
        }
    }
    
    if (n < 0) {
        fprintf(2, "sixfive: read error");
        exit(1);
    }

    // on the off chance the file ends in a number
    if (len_num > 0) {
        numbuf[len_num] = '\0'; // mark null to encapsulate number
        int num = atoi(numbuf);
        if (num != 0 && (num % 6 == 0 || num % 5 == 0)) {
            fprintf(1, "%d\n", num);
        }
    }
}


int
main (int argc, char *argv[]) {
    /*
        so argv contains [sixfive, file1, file2, ...]. could be many files. i read
        argc to tell me how many files there are. if argc < 2, print to stderr.
        enter a while loop that opens each file one by one. for a file, read char by char ?
    */

    if (argc < 2) {
        fprintf(2, "usage: sixfive [file1, file2, ...]\n");
        exit(1);
    } 

    int fd;
    for (int i = 1; i < argc; i++) {
        if ((fd = open(argv[i], O_RDONLY)) == -1) {
            fprintf(2, "sixfive: cannot open file %s\n", argv[i]); // should i exit here? idk
            exit(1);
        }
        
        // read and count numbers divisible by 5 and 6
        sixfive(fd, argv[1]);
        close(fd);
    }
    
    exit(0);    
}
