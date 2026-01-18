#include <kernel/types.h>
#include <kernel/stat.h>
#include <user/user.h>

int 
main(int argc, char *argv[]) {
    /*
        argv should contain ['sleep', '10']. meaning argc must be 2.
        i convert argv[1] to an integer, then pass to pause() from user.h
    */

    if (argc != 2) {
        // print to stderr, then exit
        fprintf(2, "usage: sleep 10\n");
        exit(1);
    }

    // convert argv[1] to integer
    int time = atoi(argv[1]);
    pause(time);
    exit(0);
}

