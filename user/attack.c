#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "kernel/riscv.h"

#define MAXLEN 200

int
main(int argc, char *argv[])
{
  /*
   * so this is called after a previous call to ./secret. ./secret writes a string to 
   * memory, then exits. secret.c writes it at data + 16. is it as simple as just
   * requesting DATASIZE mem then reading that? 
   * */

    char* base = sbrk(MAXLEN * PGSIZE);
    char* end = base + MAXLEN * PGSIZE;
    char* candidate = "This may help.";
    uint len = strlen(candidate);

    // so basically i just scan from base to end and try to search for candidate
    // this worked, but i first found a null? idk why
    for (char* p = base; p + 16 + len < end; p++) {
        if ((memcmp(candidate, p, len)) == 0) {
            printf("%s\n", p + 16);
            exit(1);
        }
    }
    
    printf("found nothing \n");
    exit(1);
}
