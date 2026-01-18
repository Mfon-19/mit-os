#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"

void memdump(char *fmt, char *data);

int
main(int argc, char *argv[])
{
  if(argc == 1){
    printf("Example 1:\n");
    int a[2] = { 61810, 2025 };
    memdump("ii", (char*) a);
    
    printf("Example 2:\n");
    memdump("S", "a string");
    
    printf("Example 3:\n");
    char *s = "another";
    memdump("s", (char *) &s);

    struct sss {
      char *ptr;
      int num1;
      short num2;
      char byte;
      char bytes[8];
    } example;
    
    example.ptr = "hello";
    example.num1 = 1819438967;
    example.num2 = 100;
    example.byte = 'z';
    strcpy(example.bytes, "xyzzy");
    
    printf("Example 4:\n");
    memdump("pihcS", (char*) &example);
    
    printf("Example 5:\n");
    memdump("sccccc", (char*) &example);
  } else if(argc == 2){
    // format in argv[1], up to 512 bytes of data from standard input.
    char data[512];
    int n = 0;
    memset(data, '\0', sizeof(data));
    while(n < sizeof(data)){
      int nn = read(0, data + n, sizeof(data) - n);
      if(nn <= 0)
        break;
      n += nn;
    }
    memdump(argv[1], data);
  } else {
    printf("Usage: memdump [format]\n");
    exit(1);
  }
  exit(0);
}

void
memdump(char *fmt, char *data)
{
  /*
   * i am supplied with fmt and data. fmt is a pointer  to the format string, and
   * data is  pointer to the data i should print out according to format. so i read format
   * char by char. i take it, then match with a format, then print to the screen and advance
   * data by that many bytes.
   * */
    
    while (*fmt != '\0' && *data != '\0') {
        char c = *fmt++; // dereference fmt, then increment to next
        
        switch (c) {
            case 'i': {
                // print 4 bytes as a 32 bit integer
                // first cast as a uint_32t type
                uint32 x = *(uint32 *)data;
                printf("%u\n", x);
                data += sizeof(uint32);
                break;
            }

            case 'p': {
                // 8 bytes as 64 bit integer, hex
                uint64 x = *(uint64 *)data;
                printf("%x\n", (uint32)x);
                data += sizeof(uint64);
                break;
            }

            case 'h': {
                // 16 bits
                uint16 x = *(uint16 *)data;
                printf("%d\n", (int)x);
                data += sizeof(uint16);
                break;
            }

            case 'c': {
                // 1 byte ascii
                printf("%c\n", *data);
                data += 1;
                break;
            }

            case 's': {
                // take the 64 bit pointer to the string
                char *p = *(char **)data; 
                // print the string
                printf("%s\n", p);
                data += sizeof(char *);
                break;
            }

            case 'S': {
                // print the rest of the data as a string
                printf("%s\n", data);
                // just set to null
                break;
            }

            default: {
                fprintf(2, "memdump: invalid format\n");
                exit(1);
            }
        }    

    }

}










