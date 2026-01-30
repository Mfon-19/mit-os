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

// for a linked list?
struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
  struct run *superfreelist;
} kmem;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  // from 0x80000000 - 0x88000000 is the range of addresses for the kernel and user processes
  // end marks the end of kernel space. so from end - 0x88000000 is for user processes
  freerange(end, (void*)PHYSTOP); 
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);

  // Calculate where superpages should start
  // We want 15 superpages at the end, so find the first 2MB boundary
  // that gives us exactly 15 superpages
  
  // Find the start of the superpage region (last 15 superpages)
  // Must be 2MB-aligned
  uint64 super_region_size = 15 * SUPERPGSIZE;  // 30MB
  char *super_start = (char*)pa_end - super_region_size;
  super_start = (char*)SUPERPGROUNDUP((uint64)super_start);  // Align up
  
  // Make sure super_start is within our range
  if(super_start < p)
    super_start = (char*)SUPERPGROUNDUP((uint64)p);

  // Free regular pages from p to super_start
  for(; p < super_start && p + PGSIZE <= (char*)pa_end; p += PGSIZE) {
    kfree(p);
  }

  // Free superpages from super_start to pa_end
  for(; p + SUPERPGSIZE <= (char*)pa_end; p += SUPERPGSIZE) {
    if((uint64)p % SUPERPGSIZE == 0) {
      superfree(p);
    } else {
      // Not aligned (shouldn't happen, but safety)
      kfree(p);
      p += PGSIZE - SUPERPGSIZE;  // adjust since loop adds SUPERPGSIZE
    }
  }
  
  // Any remaining bytes that don't fit a superpage
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE) {
    kfree(p);
  }
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
// pa points to the start of the page
// freeing the page is just adding it back to the free list
// then filling its contents with junk
void
kfree(void *pa)
{
  struct run *r;

  // panic if the addr is not a multiple of pgsize (4096), or it exceeds physical memory
  // or it bleeds into kernel data memory
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill the entire page with junk to catch dangling refs. sets them all to 1
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

void 
superfree(void *pa) {
  struct run *r;

  if(((uint64)pa % SUPERPGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("superfree");

  memset(pa, 1, SUPERPGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.superfreelist;
  kmem.superfreelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
// just returns the head of the freelist. if the freelist
// is not yet allocated, 0 will be returned
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist; // the head of the freelist

  // if the freelist has been initialized at all
  if(r)
    // pop off this block from the free list
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r)
    // fill with junk which will also wipe out the pointer to next
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r; // return pointer to start of page
}

void *
superalloc(void) {
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.superfreelist; 

  // if the freelist has been initialized at all
  if(r)
    // pop off this block from the free list
    kmem.superfreelist = r->next;
  release(&kmem.lock);

  if(r)
    // fill with junk which will also wipe out the pointer to next
    memset((char*)r, 5, SUPERPGSIZE); // fill with junk
  return (void*)r; // return pointer to start of page
}
