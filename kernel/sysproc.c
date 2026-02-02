#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  
  backtrace(); // for traps lab. idk if here is ok to keep it at
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

// traps lab
uint64
sys_sigreturn(void) {
    // need to restore registers, particularly the return address of the
    // process that called sigalarm. all this function does is restore
    // the registers. usertrap() will save them
    // so i save them in an alarm_trapframe in proc.h, now i just
    // copy it back in to trapframe
    struct proc *p = myproc();
    memmove(p->trapframe, p->alarm_trapframe, sizeof(struct trapframe));
    // handler is no longer in flight
    
    p->alarm_in_transit = 0;
    return p->trapframe->a0;
}

uint64
sys_sigalarm(void) {
    int t; // ticks
    uint64 h; // the handler function, just a pointer to it

    argint(0, &t);
    argaddr(1, &h);

    struct proc *p = myproc();
    p->ticks = t;
    p->handler = (void *)h;
    
    if (t == 0 && h == 0)
        p->alarm_enabled = 0;
    else
        p->alarm_enabled = 1;

    return 0;
}
