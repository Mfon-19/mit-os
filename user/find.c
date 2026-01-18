#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"

void run_execve(char *argv[], char *buf) {
    char *eargv[MAXARG];
    int k = 0;
    
    // copy argv into eargv
    while (argv[k] != 0 && k < MAXARG - 2) {
        eargv[k] = argv[k];
        k++;
    }

    eargv[k++] = buf; // buff becomes the last argument in eargv
    eargv[k] = 0; // terminate
    
    int pid;
    if ((pid = fork()) == 0) {
        exec(eargv[0], eargv);
        fprintf(2, "exec %s failed\n", eargv[0]);
        exit(1);
    }
    if (pid < 0) {
        fprintf(2, "finde: fork failed\n");
        exit(1);
    }
    // parent waits
    wait(0);
}

void finde(char* path, char *file_name, char* argv[]) {
    // setup data structures
    char buf[512], *p;
    int fd;
    struct dirent de;
    struct stat st;

    // open this directory
    if ((fd = open(path, O_RDONLY)) < 0) {
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }
    
    // get information about this directory and save in st
    if (fstat(fd, &st) < 0) {
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    if (st.type == T_DIR) {
        if (strlen(path) + 1 + DIRSIZ + 1 > sizeof buf) {
            printf("find: path is too long\n");
            close(fd);
            return;
         }
         
         strcpy(buf, path);
         p = buf + strlen(buf); // point p to the last element of buf
         *p++ = '/'; // mark as the start of a new directory or file
            
            // read contents of directory into de
         while (read(fd, &de, sizeof(de)) == sizeof(de)) {
              if (de.inum == 0) continue;
                
                // move the directory name to the front of p
              memmove(p, de.name, DIRSIZ);
              p[DIRSIZ] = 0; // mark as end of string
                
              if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0) continue;

                // get the status of the file
              if (stat(buf, &st) < 0) {
                  printf("find: cannot stat %s\n", buf);
                  continue;
              }

                // now if this is a directory, recurse
              if (st.type == T_DIR) finde(buf, file_name, argv);
              
              // found the file, now execute the command  
              if (strcmp(p, file_name) == 0) {
                  // fork a child to handle it
                  run_execve(argv, buf);
              }
        }
    }
    close(fd);
}


void find(char* path, char* file_name) {
    // setup data structures
    char buf[512], *p;
    int fd;
    struct dirent de;
    struct stat st;

    // open this directory
    if ((fd = open(path, O_RDONLY)) < 0) {
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }
    
    // get information about this directory and save in st
    if (fstat(fd, &st) < 0) {
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    if (st.type == T_DIR) {
        if (strlen(path) + 1 + DIRSIZ + 1 > sizeof buf) {
            printf("find: path is too long\n");
            close(fd);
            return;
         }
         
         strcpy(buf, path);
         p = buf + strlen(buf); // point p to the last element of buf
         *p++ = '/'; // mark as the start of a new directory or file
            
            // read contents of directory into de
         while (read(fd, &de, sizeof(de)) == sizeof(de)) {
              if (de.inum == 0) continue;
                
                // move the directory name to the front of p
              memmove(p, de.name, DIRSIZ);
              p[DIRSIZ] = 0; // mark as end of string
                
              if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0) continue;

                // get the status of the file
              if (stat(buf, &st) < 0) {
                  printf("find: cannot stat %s\n", buf);
                  continue;
              }

                // now if this is a directory, recurse
              if (st.type == T_DIR) find(buf, file_name);
                
                // if this is the file we're looking for
              if (strcmp(p, file_name) == 0) {
                  printf("%s\n", buf);
              }
        }
    }
    close(fd);
}

int main(int argc, char *argv[]) {
    /*
     * find dir_name file_name. i get this in argv, so if argc != 3, error.
     * it seems i can use read to look into a directory, passing in the dirent
     * struct. once in a directory, i can list all file names, and if file_name
     * is present, print to stdout. if i see a directory, recurse into it
     * 
     * for find with exec, the user types in find(0) .(1) wc(2) -exec(3) echo(4) hi(5)
     * we only need to pass in argv[4:] which would be cmd options_
     * */

    if (argc < 3) {
        fprintf(3, "usage: find dir_name file_name");
        exit(1);
    } 

    if (argc > MAXARG) {
        fprintf(2, "too many args");
        exit(1);
    }
    
    // regular find and print
    if (argc == 3) find(argv[1], argv[2]);
    
    // find and execute
    if (argc > 3) {
        // for argv, we only care about argv[4:]
        finde(argv[1], argv[2], argv + 4);
        
    }
    exit(0);
}
