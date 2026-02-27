// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"
#include "proc.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

// struct run {
//   struct run *next;
// };

// struct {
//   struct spinlock lock;
//   struct run *freelist;
// } kmem;

void
kinit()
{
  //initlock(&kmem.lock, "kmem");

  // Keep a free list per CPU to reduce contention on kalloc/kfree.
  for (int i = 0; i < NCPU; i++) {
    initlock(&cpus[i].kmem.lock, "kmem");
    cpus[i].kmem.freelist = 0;
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  push_off(); // so i can access cpuid safely
  int id = cpuid();
  pop_off(); // re-enable interrupts
  struct kmem *km = &cpus[id].kmem;

  acquire(&km->lock);
  r->next = km->freelist;
  km->freelist = r;
  release(&km->lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  push_off(); // so i can access cpuid safely
  int id = cpuid();
  pop_off(); // re-enable interrupts
  struct kmem *km = &cpus[id].kmem;

  acquire(&km->lock);
  r = km->freelist;

  if (r) 
    // happy path, this cpu has a freelist to take from
    km->freelist = r->next;
  release(&km->lock); // release my lock first before i look in another cpu's to prevent deadlock

  if (!r) {
    // this freelist is empty. take a few from neighbor
    for (int i = 0; i < NCPU; i++) {
      if (i == id) continue; // would be dumb to check myself
      struct kmem *ckm = &cpus[i].kmem;
      // acquire this cpu's lock
      acquire(&ckm->lock);
      r = ckm->freelist;

      // if this cpu has a few pages, take!
      if (r) {
        ckm->freelist = r->next;
        release(&ckm->lock);
        break;
      }
      release(&ckm->lock);
    }
  }
    
  if (r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
