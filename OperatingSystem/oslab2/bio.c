// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13

struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  struct spinlock bucket_locks[NBUCKET];
  struct buf bucket[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");

  for (int i = 0;i < NBUCKET; i++) {
    initlock(&bcache.bucket_locks[i], "bcache.bucket");
    bcache.bucket[i].next = 0;
  }


  int bucket_index = 0;
  for(b = bcache.buf; b < bcache.buf + NBUF; b++){
    initsleeplock(&b->lock, "buffer");
    b->refcnt = 0;
    b->dev = -1;  // Mark as unused
    b->blockno = -1;
    b->valid = 0;
    
    // Add to current bucket
    b->next = bcache.bucket[bucket_index].next;
    bcache.bucket[bucket_index].next = b;
    // Move to next bucket for next buffer
    bucket_index = (bucket_index + 1) % NBUCKET;
  }
}

static uint
bhash(uint dev, uint blockno) {
  return (dev + blockno) % NBUCKET;
}

static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  uint key = bhash(dev, blockno);

  // First, check if block is cached
  acquire(&bcache.bucket_locks[key]);
  for(b = bcache.bucket[key].next; b != 0; b = b->next) {
    if(b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(&bcache.bucket_locks[key]);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.bucket_locks[key]);

  // Block not cached, need to find an unused buffer
  // We'll search through all buckets to find one
  for(int i = 0; i < NBUCKET; i++) {
    uint search_key = (key + i) % NBUCKET;
    acquire(&bcache.bucket_locks[search_key]);
    
    // Search for unused buffer in this bucket
    for(b = bcache.bucket[search_key].next; b != 0; b = b->next) {
      if(b->refcnt == 0) {
        // Found unused buffer, check if we need to move it
        if(search_key != key) {
          // Remove from current bucket
          struct buf *prev = &bcache.bucket[search_key];
          while(prev->next != 0 && prev->next != b) {
            prev = prev->next;
          }
          if(prev->next == b) {
            prev->next = b->next;
          }
          release(&bcache.bucket_locks[search_key]);
          
          // Add to correct bucket
          acquire(&bcache.bucket_locks[key]);
          b->next = bcache.bucket[key].next;
          bcache.bucket[key].next = b;
          release(&bcache.bucket_locks[key]);
        } else {
          // Buffer is already in correct bucket
          release(&bcache.bucket_locks[search_key]);
        }
        
        // Initialize buffer
        b->dev = dev;
        b->blockno = blockno;
        b->valid = 0;
        b->refcnt = 1;
        
        acquiresleep(&b->lock);
        return b;
      }
    }
    release(&bcache.bucket_locks[search_key]);
  }
  
  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  uint key = bhash(b->dev, b->blockno);
  acquire(&bcache.bucket_locks[key]);
  b->refcnt--;
  release(&bcache.bucket_locks[key]);

}

void
bpin(struct buf *b) {

  uint key = bhash(b->dev, b->blockno);
  acquire(&bcache.bucket_locks[key]);
  b->refcnt++;
  release(&bcache.bucket_locks[key]);
}

void
bunpin(struct buf *b) {
  uint key = bhash(b->dev, b->blockno);
  acquire(&bcache.bucket_locks[key]);
  b->refcnt--;
  release(&bcache.bucket_locks[key]);
}


