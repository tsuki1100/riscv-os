#ifndef BUF_H
#define BUF_H

#include "types.h"  // 添加这个
#include "proc.h"

struct buf {
  int valid;           // 数据是否已从磁盘读取
  int disk;            // 磁盘是否"拥有"缓冲区
  uint dev;            // 设备号
  uint blockno;        // 块号
  struct spinlock lock; // 保护缓冲区的锁
  uint refcnt;         // 引用计数
  struct buf *prev;    // LRU缓存列表前驱
  struct buf *next;    // LRU缓存列表后继
  uchar data[BSIZE];   // 数据
};

#endif