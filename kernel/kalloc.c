// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
  // uniquely identifies every page. index is just pa / 4096
  uint8 pages[NPAGES];
} kmem;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  memset(kmem.pages, 0, sizeof(kmem.pages));
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE) {
    incrpincount((uint64)p);
    kfree(p);
  }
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

  // decrement the pincount for this page. only free if pincount == 0
  acquire(&kmem.lock);
  int index = ((uint64)(pa - (uint64)end)) / PGSIZE;
  kmem.pages[index]--;
  if (kmem.pages[index] > 0) {
    release(&kmem.lock);
    return;
  }

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r) {
    memset((char*)r, 5, PGSIZE); // fill with junk
    // need to set the pincount of this page to 1
    incrpincount((uint64)r);
  }
  return (void*)r;
}

void
incrpincount(uint64 pa) {
    acquire(&kmem.lock);
    int index = (pa - (uint64)end) / PGSIZE;
    kmem.pages[index]++;
    release(&kmem.lock);
}

uint8
decr_and_get_pincount(uint64 pa) { 
    uint8 pcount;
    acquire(&kmem.lock);
    int index = (pa - (uint64)end) / PGSIZE;
    kmem.pages[index]--;
    pcount = kmem.pages[index];
    release(&kmem.lock);
    return pcount;
}
