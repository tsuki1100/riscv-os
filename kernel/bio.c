#include "bio.h"
#include "fs.h"
#include "riscv.h"
#include "proc.h"
#include "printf.h"
#include <string.h>

#define NBUF 30  // 缓冲区数量

struct {
  struct spinlock lock;
  struct buf buf[NBUF];
  struct buf head;
} bcache;//块缓存

// 初始化块缓存
void binit(void) {
  struct buf *b;
  
  init_lock(&bcache.lock, "bcache");  // init_lock现在在proc.h中声明
  
  // 创建双向链表
  bcache.head.prev = &bcache.head;
  bcache.head.next = &bcache.head;
  
  for (b = bcache.buf; b < bcache.buf + NBUF; b++) {
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    init_lock(&b->lock, "buffer");
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
}

// 从缓存中查找块，如果未找到则分配缓冲区
static struct buf* bget(uint dev, uint blockno) {
  struct buf *b;
  
  acquire(&bcache.lock);
  
  // 检查块是否已在缓存中
  for (b = bcache.head.next; b != &bcache.head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(&bcache.lock);
      acquire(&b->lock);
      return b;
    }
  }
  
  // 未缓存，回收最近最少使用的未使用缓冲区
  for (b = bcache.head.prev; b != &bcache.head; b = b->prev) {
    if (b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&bcache.lock);
      acquire(&b->lock);
      return b;
    }
  }
  
  // 没有可用缓冲区
  printf("bget: no buffers\n");
  release(&bcache.lock);
  return 0;
}

// 读取磁盘块，返回缓冲区指针
struct buf* bread(uint dev, uint blockno) {
  struct buf *b;
  
  b = bget(dev, blockno);
  if (!b)
    return 0;
    
  if (!b->valid) {
    // 如果读取超级块（块1），则返回模拟的超级块数据
    if (blockno == 1 && dev == 1) {
      extern struct superblock sb;
      memmove(b->data, &sb, sizeof(sb));
    }
    else if (blockno >= sb.inodestart && blockno < sb.bmapstart && dev == 1) {
      if (blockno == sb.inodestart) {
        // 初始化第一个inode块：setup root inode at correct offset
        memset(b->data, 0, BSIZE);
        struct dinode *root_dip = (struct dinode*)b->data + (ROOTINO % IPB);
        root_dip->type = T_DIR;
        root_dip->nlink = 1;
        root_dip->size = 0;
      } else {
        memset(b->data, 0, BSIZE);
      }
    }
    else {
      // 其他块返回空数据
      memset(b->data, 0, BSIZE);
    }
    b->valid = 1;
  }
  return b;
}

// 将缓冲区内容写入磁盘，必须已锁定
void bwrite(struct buf *b) {
  if (!b)
    return;
    
  // 虚拟磁盘写
  // virtio_disk_rw(b, 1);
  
  // 对于内存模拟，不做实际写入
}

// 释放锁定的缓冲区
void brelse(struct buf *b) {
  if (!b)
    return;
    
  release(&b->lock);
  
  acquire(&bcache.lock);
  b->refcnt--;
  if (b->refcnt == 0) {
    // 移动到MRU位置
    b->next->prev = b->prev;
    b->prev->next = b->next;
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
  
  release(&bcache.lock);
}

// 增加缓冲区引用计数
void bpin(struct buf *b) {
  acquire(&bcache.lock);
  b->refcnt++;
  release(&bcache.lock);
}

// 减少缓冲区引用计数
void bunpin(struct buf *b) {
  acquire(&bcache.lock);
  b->refcnt--;
  release(&bcache.lock);
}


