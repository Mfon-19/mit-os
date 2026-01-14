#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    char buf[512];

    int n;
    for (;;) {
        // read from stdin (fd 0) into buf
        if ((n = read(0, buf, sizeof(buf)) == 0)) {
            break;
        }
        if (n < 0) {
            fprintf(stderr, "an error occured while reading\n");
        }
        if (write(1, buf, n) != n) {
            fprintf(stderr, "an error occured while writing\n");
        }
    }   
    return 0;
}
