#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "kernel/riscv.h"

// this datasize is 8 pages
#define DATASIZE (8*4096)

char data[DATASIZE];

int
main(int argc, char *argv[])
{
  if(argc != 2){
    printf("Usage: secret the-secret\n");
    exit(1);
  }
    
  strcpy(data, "This may help.");

  // copy argv[1] into &data + 16. 
  // argv[1] is just the secret string
  strcpy(data + 16, argv[1]);

  exit(0);
}

