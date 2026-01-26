#include "kernel/param.h"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/syscall.h"
#include "user/user.h"

void usage(char *s) {
  fprintf(2, "Usage: %s <mask> <path> <command>\n", s);
  exit(1);
}

// Sandbox a command by disallowing system calls in mask and
// system calls that are using path
int
main(int argc, char *argv[])
{
    /*
     * argv = [sandbox, mask, path (-), command]
     * */
  int i;
  int n = 2;
  int mask = 1;
  char *nargv[MAXARG];

  if(argc < 4) {
    usage(argv[0]);
  }
  
  // if the first char of the mask is not in range 0 - 9
  if(argv[mask][0] < '0' || argv[mask][0] > '9'){
    usage(argv[0]);
  }

  n += 1; // skip path, command starts at argv[3]
    
  // strip off the first n arguments to sandbox
  for(i = n; i < argc && i < MAXARG; i++){
    nargv[i-n] = argv[i]; // this will contain all from command to the end, i.e argv[3:]
  }
  nargv[argc-n] = 0;

  int pid = fork();
  if(pid < 0) {
    printf("%s: exec fork failed\n", argv[0]);
    exit(1);
  }
  if(pid == 0) {
    // i guess interpose is expected to not return -1. so maybe i'll return some other number indicating
    // this system call is blocked?
    if (interpose(atoi(argv[mask]), argv[mask+1]) < 0) {
      printf("%s: interpose failed", argv[0]);
      exit(1);
    }
    exec(nargv[0], nargv); // nargv[0] is the command to be run
    printf("%s: exec %s failed\n", argv[0], nargv[0]);
    exit(1);
  } else {
    wait(0);
  }
  
  return 0;
}
