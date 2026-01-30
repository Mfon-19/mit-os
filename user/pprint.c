#include "kernel/param.h"
#include "kernel/fcntl.h"
#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"
#include "kernel/vm.h"


int main() {
    printf("starting print...\n\n");
    kpgtbl();
    exit(0);
}
