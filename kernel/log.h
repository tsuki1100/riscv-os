#ifndef LOG_H
#define LOG_H

#include "types.h"


struct superblock;
struct buf;

void initlog(int dev, struct superblock *sb);
void begin_op(void);
void end_op(void);
void log_write(struct buf *b);

#endif