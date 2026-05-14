#include "fs.h"
#include "bio.h"
#include "log.h"
#include "proc.h"
#include "printf.h"
#include <string.h>

#define NFILE 100  // 系统打开文件最大数

struct {
  struct spinlock lock;
  struct file file[NFILE];
} ftable;

// 设备函数表
struct devsw devsw[10];

// 初始化文件表
void fileinit(void) {
  init_lock(&ftable.lock, "ftable");
}

// 分配文件结构
struct file* filealloc(void) {
  struct file *f;
  
  acquire(&ftable.lock);
  for (f = ftable.file; f < ftable.file + NFILE; f++) {
    if (f->ref == 0) {
      f->ref = 1;
      release(&ftable.lock);
      return f;
    }
  }
  release(&ftable.lock);
  return 0;
}

// 增加文件引用计数
struct file* filedup(struct file *f) {
  acquire(&ftable.lock);
  if (f->ref < 1) {
    printf("filedup\n");
    release(&ftable.lock);
    return 0;
  }
  f->ref++;
  release(&ftable.lock);
  return f;
}

// 关闭文件
void fileclose(struct file *f) {
  struct file ff;
  
  acquire(&ftable.lock);
  if (f->ref < 1) {
    printf("fileclose\n");
    release(&ftable.lock);
    return;
  }
  
  if (--f->ref > 0) {
    release(&ftable.lock);
    return;
  }
  
  ff = *f;
  f->ref = 0;
  f->type = FD_NONE;
  release(&ftable.lock);
  
  if (ff.type == FD_INODE || ff.type == FD_DEVICE) {
    begin_op();
    iput(ff.ip);
    end_op();
  }
}

// 从文件读取数据
int fileread(struct file *f, uint64 addr, int n) {
  int r = 0;
  
  if (f->readable == 0)
    return -1;
    
  if (f->type == FD_DEVICE) {
    if (f->major < 0 || f->major >= 10 || !devsw[f->major].read)
      return -1;
    r = devsw[f->major].read(1, addr, n);
  } else if (f->type == FD_INODE) {
    ilock(f->ip);
    if ((r = readi(f->ip, 1, addr, f->off, n)) > 0)
      f->off += r;
    iunlock(f->ip);
  } else {
    printf("fileread\n");
  }
  
  return r;
}

// 向文件写入数据
int filewrite(struct file *f, uint64 addr, int n) {
  int r, ret = 0;
  
  if (f->writable == 0)
    return -1;
    
  if (f->type == FD_DEVICE) {
    if (f->major < 0 || f->major >= 10 || !devsw[f->major].write)
      return -1;
    ret = devsw[f->major].write(1, addr, n);
  } else if (f->type == FD_INODE) {
    int max = BSIZE;  // 简化版本
    int i = 0;
    
    while (i < n) {
      int n1 = n - i;
      if (n1 > max)
        n1 = max;
        
      begin_op();
      ilock(f->ip);
      
      // 简化：直接写入
      // writei需要实现
      
      iunlock(f->ip);
      end_op();
      
      i += n1;
    }
    ret = (i == n ? n : -1);
  } else {
    printf("filewrite\n");
  }
  
  return ret;
}

