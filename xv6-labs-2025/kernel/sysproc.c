#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "vm.h"
#include "fcntl.h"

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

// MMAP lab
static int 
overlaps_any_vma(uint64 a, uint64 next) {
  struct proc *p = myproc();

  if (next <= a)
    return 1;

  for (int i = 0; i < 16; i++) {
    struct vma *v = &p->vmas[i];
    uint64 vstart = v->addr;
    uint64 vend = v->addr + v->length;

    if (vstart == 0 || v->length == 0)
      continue;

    if (a < vend && vstart < next)
      return 1;
  }

  return 0;
}

static int
vma_writeback(struct vma *vma, uint64 start, uint64 end)
{
  if((vma->flags & MAP_SHARED) == 0 || (vma->perms & PROT_WRITE) == 0)
    return 0;
  if(vma->file == 0 || vma->file->type != FD_INODE)
    return 0;

  for(uint64 a = start; a < end; a += PGSIZE){
    uint64 off;
    uint64 n;

    if(!ismapped(myproc()->pagetable, a))
      continue;

    off = vma->off + (a - vma->addr);

    begin_op();
    ilock(vma->file->ip);
    if(off >= vma->file->ip->size){
      iunlock(vma->file->ip);
      end_op();
      continue;
    }
    n = vma->file->ip->size - off;
    if(n > PGSIZE)
      n = PGSIZE;
    if(writei(vma->file->ip, 1, a, (uint)off, (uint)n) != (int)n){
      iunlock(vma->file->ip);
      end_op();
      return -1;
    }
    iunlock(vma->file->ip);
    end_op();
  }

  return 0;
}

uint64
sys_mmap(void)
{
  // Get all parameters passed to mmap
  uint64 addr;
  uint64 lenp;
  int len;
  int prot;
  int flags;
  int fd;
  int offset;

  argaddr(0, &addr);
  argint(1, &len);
  argint(2, &prot);
  argint(3, &flags);
  argint(4, &fd);
  argint(5, &offset);

  struct proc *p = myproc();
  struct file *f;
  uint64 low;
  uint64 found;

  if (len <= 0)
    return -1;
  if (offset < 0 || (offset % PGSIZE) != 0)
    return -1;
  if ((flags & (MAP_SHARED | MAP_PRIVATE)) == 0)
    return -1;
  if ((flags & MAP_SHARED) && (flags & MAP_PRIVATE))
    return -1;
  if (fd < 0 || fd >= NOFILE)
    return -1;
  f = p->ofile[fd];
  if (f == 0 || f->type != FD_INODE)
    return -1;
  if ((flags & MAP_SHARED) && (prot & PROT_WRITE) && f->writable == 0)
    return -1;

  lenp = PGROUNDUP((uint64)len);
  if (lenp == 0 || lenp >= TRAPFRAME)
    return -1;

  // Find an unmapped address
  low = PGROUNDUP(p->sz);
  found = MAXVA;
  for (uint64 a = PGROUNDDOWN(TRAPFRAME - lenp); ; a -= PGSIZE) {
    if (a < low)
      break;
    if (!overlaps_any_vma(a, a + lenp)) {
      found = a;
      break;
    }
    if (a < PGSIZE)
      break;
  }

  // No free virtual address found
  if (found == MAXVA)
    return -1;
  addr = found;

  // Find a free slot in the process' vma array to insert this
  int i;
  for (i = 0; i < 16; i++) {
    if (p->vmas[i].addr == 0) {
      // This slot is free. Use it
      struct vma *vma = &p->vmas[i];
      vma->addr = addr;
      vma->length = lenp;
      vma->file = f;
      vma->off = offset;
      vma->perms = prot;
      vma->flags = flags;
      filedup(vma->file); // Increment refcount on file
      return addr;
    }
  }

  return -1;
}

uint64
sys_munmap(void)
{
  uint64 addr;
  uint64 lenp;
  uint64 end;
  int len;

  argaddr(0, &addr);
  argint(1, &len);

  if(len <= 0 || (addr % PGSIZE) != 0)
    return -1;

  lenp = PGROUNDUP((uint64)len);
  if(addr + lenp < addr)
    return -1;
  end = addr + lenp;

  struct proc *p = myproc();
  for (int i = 0; i < 16; i++) {
    struct vma *vma = &p->vmas[i];
    uint64 vstart = vma->addr;
    uint64 vend = vma->addr + vma->length;

    if(vstart == 0 || vma->length == 0)
      continue;
    if(vstart > addr || end > vend)
      continue;

    // Lab assumption: munmap removes either the whole VMA,
    // or a prefix, or a suffix (no hole punching in the middle).
    if(addr > vstart && end < vend)
      return -1;

    if(vma_writeback(vma, addr, end) < 0)
      return -1;

    uvmunmap(p->pagetable, addr, lenp / PGSIZE, 1);

    if(addr == vstart && end == vend){
      fileclose(vma->file);
      memset(vma, 0, sizeof(*vma));
    } else if(addr == vstart){
      vma->addr = end;
      vma->off += (int)lenp;
      vma->length = vend - end;
    } else if(end == vend){
      vma->length = addr - vstart;
    }

    return 0;
  }
  return -1;
}
