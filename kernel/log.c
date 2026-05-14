#include "log.h"
#include "fs.h"
#include "bio.h"
#include "buf.h"
#include "proc.h"
#include "printf.h"
#include <string.h>

#define LOGBLOCKS 30  // 最大日志块数

// 日志头结构
struct logheader {
  int n;
  int block[LOGBLOCKS];
};

struct log {
  struct spinlock lock;
  int start;           // 日志起始块
  int outstanding;     // 正在执行的FS系统调用数
  int committing;      // 是否正在提交
  int dev;             // 设备号
  struct logheader lh;
};

struct log log;

// 从日志中恢复
static void recover_from_log(void) {
  // 简化版本：不清除日志
  log.lh.n = 0;
}

// 初始化日志系统
void initlog(int dev, struct superblock *sb) {
  if (sizeof(struct logheader) >= BSIZE) {
    printf("initlog: too big logheader\n");
    return;
  }
  
  init_lock(&log.lock, "log");
  log.start = sb->logstart;
  log.dev = dev;
  log.outstanding = 1;  // 模拟：始终保持事务打开
  recover_from_log();
}

// 每个FS系统调用开始时调用
void begin_op(void) {
  acquire(&log.lock);
  while (1) {
    if (log.committing) {
      sleep(&log, &log.lock);
    } else {
      log.outstanding++;
      release(&log.lock);
      break;
    }
  }
}

// 每个FS系统调用结束时调用
void end_op(void) {
  int do_commit = 0;
  
  acquire(&log.lock);
  log.outstanding--;
  if (log.committing) {
    printf("log.committing\n");
    release(&log.lock);
    return;
  }
  
  if (log.outstanding == 0) {
    do_commit = 1;
    log.committing = 1;
  } else {
    // 唤醒等待日志空间的进程
    wakeup(&log);
  }
  
  release(&log.lock);
  
  if (do_commit) {
    // 提交事务
    // commit();  // 简化版本不实现完整提交
    acquire(&log.lock);
    log.committing = 0;
    wakeup(&log);
    release(&log.lock);
  }
}

// 记录缓冲区修改到日志
void log_write(struct buf *b) {
  int i;
  
  acquire(&log.lock);
  if (log.lh.n >= LOGBLOCKS) {
    printf("log_write: too big a transaction\n");
    release(&log.lock);
    return;
  }
  
  if (log.outstanding < 1) {
    printf("log_write outside of trans\n");
    release(&log.lock);
    return;
  }
  
  for (i = 0; i < log.lh.n; i++) {
    if (log.lh.block[i] == b->blockno) {
      break;  // 日志吸收
    }
  }
  
  log.lh.block[i] = b->blockno;
  if (i == log.lh.n) {
    bpin(b);
    log.lh.n++;
  }
  
  release(&log.lock);
}

