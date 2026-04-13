// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"
#define NCPU 8
// #define NAMELENGHTH 16
void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem[NCPU];

struct spinlock global_kmem_lock;

void
kinit()
{
  initlock(&global_kmem_lock, "kmem_global");
  for (int i = 0; i < NCPU; i++) {
    initlock(&kmem[i].lock, "kmem");
    kmem[i].freelist = 0;
  }
  
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE) {
    kfree(p);
  }
    
}

int
cpu_id() {
  // return current cpu's id;
  push_off();
  int id = r_tp();
  pop_off();
  return id;
}


// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;
  int id  = cpu_id();
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem[id].lock);
  r->next = kmem[id].freelist;
  kmem[id].freelist = r;
  release(&kmem[id].lock);
}




// Attempt to steal one page from other CPUs' kmem
struct run*
steal_memory(int theft_id) {
  struct run *r = 0;
  
  acquire(&global_kmem_lock);
  
  // Try to find a victim CPU to steal from
  for (int victim = 0; victim < NCPU; victim++) {
    if (victim == theft_id) continue;
    
    acquire(&kmem[victim].lock);
    if (kmem[victim].freelist) {
      // allocate one page from victim's freelist
      r = kmem[victim].freelist;
      kmem[victim].freelist = r->next;
      release(&kmem[victim].lock);
      break;
    }
    release(&kmem[victim].lock);
  }
  
  release(&global_kmem_lock);
  return r;
}



// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;
  int id = cpu_id();
  
  acquire(&kmem[id].lock);
  r = kmem[id].freelist;
  if(r) {
    kmem[id].freelist = r->next;
    release(&kmem[id].lock);
  } else {
    r = steal_memory(id);
    release(&kmem[id].lock);
  }
    
  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
