#ifndef BIO_H
#define BIO_H

#include "buf.h"
#include "types.h"

void binit(void);//初始化缓冲区
struct buf* bread(uint dev, uint blockno);//读取磁盘块，返回缓冲区指针
void bwrite(struct buf *b);//将缓冲区写入磁盘
void brelse(struct buf *b);//释放缓冲区
void bpin(struct buf *b);//增加缓冲区引用计数
void bunpin(struct buf *b);//减少缓冲区引用计数

#endif