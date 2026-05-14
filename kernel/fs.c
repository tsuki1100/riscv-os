#include "fs.h"
#include "bio.h"   // 添加bio.h头文件
#include "log.h"   // 添加log.h头文件
#include "proc.h"
#include "printf.h"
#include  "string.h"

struct superblock sb;


// 读取超级块
static void readsb(int dev, struct superblock *sb) {
  struct buf *bp;
  
  bp = bread(dev, 1);  // 超级块在块1
  memmove(sb, bp->data, sizeof(*sb));
  brelse(bp);
}

// 修改 fsinit 函数
void fsinit(int dev) {
  // 如果内存中没有超级块，就创建一个简单的模拟文件系统
  if (sizeof(struct superblock) >= BSIZE) {
    printf("fsinit: superblock too big\n");
    return;
  }
  
  // 初始化模拟的超级块
  sb.magic = FSMAGIC;
  sb.size = 1000;           // 总共1000个块
  sb.nblocks = 900;         // 900个数据块
  sb.ninodes = 100;         // 100个inode
  sb.nlog = 10;             // 10个日志块
  sb.logstart = 2;          // 日志从块2开始
  sb.inodestart = 12;       // inode从块12开始
  sb.bmapstart = 20;        // 位图从块20开始
  
  printf("Created simulated file system: %d blocks, %d inodes\n", 
         sb.nblocks, sb.ninodes);
  
  // 初始化日志系统
  initlog(dev, &sb);
}

// 清零一个块 - 重命名以避免与标准库冲突
static void bzero_block(int dev, int bno) {
  struct buf *bp;
  
  bp = bread(dev, bno);
  memset(bp->data, 0, BSIZE);
  log_write(bp);
  brelse(bp);
}

// 分配一个清零的磁盘块
static uint balloc(uint dev) {
  int b, bi, m;
  struct buf *bp;
  
  bp = 0;
  for (b = 0; b < sb.size; b += BPB) {
    bp = bread(dev, BBLOCK(b, sb));
    for (bi = 0; bi < BPB && b + bi < sb.size; bi++) {
      m = 1 << (bi % 8);
      if ((bp->data[bi/8] & m) == 0) {  // 空闲块
        bp->data[bi/8] |= m;  // 标记为已使用
        log_write(bp);
        brelse(bp);
        bzero_block(dev, b + bi);
        return b + bi;
      }
    }
    brelse(bp);
  }
  
  printf("balloc: out of blocks\n");
  return 0;
}

// 释放磁盘块
static void bfree(int dev, uint b) {
  struct buf *bp;
  int bi, m;
  
  bp = bread(dev, BBLOCK(b, sb));
  bi = b % BPB;
  m = 1 << (bi % 8);
  if ((bp->data[bi/8] & m) == 0) {
    printf("freeing free block\n");
    brelse(bp);
    return;
  }
  
  bp->data[bi/8] &= ~m;
  log_write(bp);
  brelse(bp);
}

// inode表
struct {
  struct spinlock lock;
  struct inode inode[50];  // NINODE
} itable;

// 初始化inode表
void iinit() {
  init_lock(&itable.lock, "itable");
  for (int i = 0; i < 50; i++) {
    init_lock(&itable.inode[i].lock, "inode");
  }
}

// 查找或分配内存inode - 改为静态函数，与头文件声明一致
static struct inode* iget(uint dev, uint inum) {
  struct inode *ip, *empty;

  acquire(&itable.lock);

  // 检查inode是否已在表中
  empty = 0;
  for (ip = &itable.inode[0]; ip < &itable.inode[50]; ip++) {
    if (ip->ref > 0 && ip->dev == dev && ip->inum == inum) {
      ip->ref++;
      release(&itable.lock);
      return ip;
    }
    if (empty == 0 && ip->ref == 0) {
      empty = ip;  // 记住空槽位
    }
  }

  // 重用inode表项
  if (empty == 0) {
    printf("iget: no inodes\n");
    release(&itable.lock);
    return 0;
  }

  ip = empty;
  // 如果是不同的 inode 才需要失效，同一 (dev, inum) 保留缓存数据
  if (ip->dev != dev || ip->inum != inum) {
    ip->valid = 0;
  }
  ip->dev = dev;
  ip->inum = inum;
  ip->ref = 1;
  release(&itable.lock);

  return ip;
}

// 分配新的inode
struct inode* ialloc(uint dev, short type) {
  static uint next_inum = ROOTINO + 1;  // skip root inode (1)
  
  // 限制inode数量
  if (next_inum >= sb.ninodes) {
    printf("ialloc: no free inodes\n");
    return 0;
  }
  
  // 分配内存inode
  struct inode *ip = iget(dev, next_inum);
  if (!ip) {
    printf("ialloc: iget failed\n");
    return 0;
  }
  
  acquire(&ip->lock);
  ip->type = type;
  ip->major = 0;
  ip->minor = 0;
  ip->nlink = 1;
  ip->size = 0;
  memset(ip->addrs, 0, sizeof(ip->addrs));
  ip->valid = 1;
  iupdate(ip);  // 持久化到磁盘
  release(&ip->lock);

  next_inum++;
  
  return ip;
}

// 锁住inode，如果需要从磁盘读取
void ilock(struct inode *ip) {
  struct buf *bp;
  struct dinode *dip;
  
  if (ip == 0 || ip->ref < 1) {
    printf("ilock\n");
    return;
  }
  
  acquire(&ip->lock);
  
  if (ip->valid == 0) {
    bp = bread(ip->dev, IBLOCK(ip->inum, sb));
    dip = (struct dinode*)bp->data + ip->inum % IPB;
    ip->type = dip->type;
    ip->major = dip->major;
    ip->minor = dip->minor;
    ip->nlink = dip->nlink;
    ip->size = dip->size;
    memmove(ip->addrs, dip->addrs, sizeof(ip->addrs));
    brelse(bp);
    ip->valid = 1;
    
    if (ip->type == 0) {
      printf("ilock: no type\n");
      release(&ip->lock);
      return;
    }
  }
}

// 解锁inode
void iunlock(struct inode *ip) {
  if (ip == 0 || ip->ref < 1) {
    printf("iunlock\n");
    return;
  }
  
  release(&ip->lock);
}

// 更新磁盘inode
void iupdate(struct inode *ip) {
  struct buf *bp;
  struct dinode *dip;
  
  bp = bread(ip->dev, IBLOCK(ip->inum, sb));
  dip = (struct dinode*)bp->data + ip->inum % IPB;
  dip->type = ip->type;
  dip->major = ip->major;
  dip->minor = ip->minor;
  dip->nlink = ip->nlink;
  dip->size = ip->size;
  memmove(dip->addrs, ip->addrs, sizeof(ip->addrs));
  log_write(bp);
  brelse(bp);
}

// 增加inode引用计数
struct inode* idup(struct inode *ip) {
  acquire(&itable.lock);
  ip->ref++;
  release(&itable.lock);
  return ip;
}

// 释放inode引用
void iput(struct inode *ip) {
  acquire(&itable.lock);
  
  if (ip->ref == 1 && ip->valid && ip->nlink == 0) {
    // inode没有链接且没有其他引用：截断并释放
    acquire(&ip->lock);
    
    release(&itable.lock);
    
    // itrunc(ip);  // 简化版本不实现截断
    ip->type = 0;
    iupdate(ip);
    ip->valid = 0;
    
    release(&ip->lock);
    
    acquire(&itable.lock);
  }
  
  ip->ref--;
  release(&itable.lock);
}

// 解锁并释放inode
void iunlockput(struct inode *ip) {
  iunlock(ip);
  iput(ip);
}

// 获取inode的块映射
static uint bmap(struct inode *ip, uint bn) {
  uint addr, *a;
  struct buf *bp;
  
  if (bn < NDIRECT) {
    if ((addr = ip->addrs[bn]) == 0) {
      addr = balloc(ip->dev);
      if (addr == 0)
        return 0;
      ip->addrs[bn] = addr;
    }
    return addr;
  }
  bn -= NDIRECT;
  
  if (bn < NINDIRECT) {
    if ((addr = ip->addrs[NDIRECT]) == 0) {
      addr = balloc(ip->dev);
      if (addr == 0)
        return 0;
      ip->addrs[NDIRECT] = addr;
    }
    bp = bread(ip->dev, addr);
    a = (uint*)bp->data;
    if ((addr = a[bn]) == 0) {
      addr = balloc(ip->dev);
      if (addr) {
        a[bn] = addr;
        log_write(bp);
      }
    }
    brelse(bp);
    return addr;
  }
  
  printf("bmap: out of range\n");
  return 0;
}

// 读取inode数据
int readi(struct inode *ip, int user_dst, uint64 dst, uint off, uint n) {
  uint tot, m;
  struct buf *bp;

  if (off > ip->size || off + n < off)
    return 0;
  if (off + n > ip->size)
    n = ip->size - off;

  for (tot = 0; tot < n; tot += m, off += m, dst += m) {
    uint addr = bmap(ip, off / BSIZE);
    if (addr == 0)
      break;
    bp = bread(ip->dev, addr);
    m = n - tot;
    if (m > BSIZE - off % BSIZE)
      m = BSIZE - off % BSIZE;
    
    // 简化版本：直接内存拷贝
    if (user_dst) {
      // 用户空间拷贝需要页表支持
      memmove((void*)dst, bp->data + (off % BSIZE), m);
    } else {
      memmove((void*)dst, bp->data + (off % BSIZE), m);
    }
    
    brelse(bp);
  }
  return tot;
}

// 查找目录项
// 在 dirlookup 函数中，使用我们自己的 strncmp
struct inode* dirlookup(struct inode *dp, char *name, uint *poff) {
  uint off, inum;
  struct dirent de;
  
  if (dp->type != T_DIR) {
    printf("dirlookup not DIR\n");
    return 0;
  }
  
  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de)) {
      printf("dirlookup read\n");
      return 0;
    }
    if (de.inum == 0)
      continue;
    if (strncmp(name, de.name, DIRSIZ) == 0) {  // 使用我们自己的 strncmp
      if (poff)
        *poff = off;
      inum = de.inum;
      return iget(dp->dev, inum);
    }
  }
  
  return 0;
}

// 写入inode数据
int writei(struct inode *ip, int user_src, uint64 src, uint off, uint n) {
  uint tot, m;
  struct buf *bp;

  if (off > ip->size || off + n < off)
    return -1;
  if (off + n > MAXFILE * BSIZE)
    return -1;

  for (tot = 0; tot < n; tot += m, off += m, src += m) {
    uint addr = bmap(ip, off / BSIZE);
    if (addr == 0)
      break;
    bp = bread(ip->dev, addr);
    m = n - tot;
    if (m > BSIZE - off % BSIZE)
      m = BSIZE - off % BSIZE;

    if (user_src) {
      // 用户空间数据：需要从用户空间复制
      memmove(bp->data + (off % BSIZE), (void *)src, m);
    } else {
      memmove(bp->data + (off % BSIZE), (void *)src, m);
    }

    log_write(bp);
    brelse(bp);
  }

  if (off > ip->size)
    ip->size = off;

  iupdate(ip);
  return tot;
}

// 在目录中创建一个新目录项
int dirlink(struct inode *dp, char *name, uint inum) {
  int off;
  struct dirent de;
  struct inode *ip;

  // 检查名称是否已存在
  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iput(ip);
    return -1;
  }

  // 找到空目录项位置
  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      break;
    if (de.inum == 0)
      break;
  }

  strncpy(de.name, name, DIRSIZ);
  de.inum = inum;

  if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    return -1;

  return 0;
}

// 获取inode状态信息
void stati(struct inode *ip, void *st) {
  // 将inode元数据复制到stat结构中
  // stat结构: dev(4) inum(4) type(2) nlink(2) size(8)
  uint *p = (uint *)st;
  p[0] = ip->dev;
  p[1] = ip->inum;
  p[2] = ip->type;
  p[3] = ip->nlink;
  p[4] = ip->size;
  p[5] = 0;
}

// 路径名解析辅助函数
static char* skipelem(char *path, char *name) {
  char *s;
  int len;
  
  while (*path == '/')
    path++;
  if (*path == 0)
    return 0;
    
  s = path;
  while (*path != '/' && *path != 0)
    path++;
  len = path - s;
  
  if (len >= DIRSIZ)
    memmove(name, s, DIRSIZ);
  else {
    memmove(name, s, len);
    name[len] = 0;
  }
  
  while (*path == '/')
    path++;
    
  return path;
}

// 根据路径名查找inode
static struct inode* namex(char *path, int nameiparent, char *name) {
  struct inode *ip, *next;
  
  if (*path == '/') {
    ip = iget(1, ROOTINO);  // 假设设备1为根设备
  } else {
    // 使用当前进程的当前目录
    if (current_process && current_process->pagetable) {
      // 简化：暂时返回根目录
      ip = iget(1, ROOTINO);
    } else {
      ip = iget(1, ROOTINO);
    }
  }
  
  while ((path = skipelem(path, name)) != 0) {
    ilock(ip);
    if (ip->type != T_DIR) {
      iunlockput(ip);
      return 0;
    }
    
    if (nameiparent && *path == '\0') {
      // 停在父目录
      iunlock(ip);
      return ip;
    }
    
    if ((next = dirlookup(ip, name, 0)) == 0) {
      iunlockput(ip);
      return 0;
    }
    
    iunlockput(ip);
    ip = next;
  }
  
  if (nameiparent) {
    iput(ip);
    return 0;
  }
  
  return ip;
}

// 根据路径名查找inode，使用完整的路径遍历逻辑
struct inode* namei(char *path) {
  char name[DIRSIZ];
  return namex(path, 0, name);
}

// 根据路径查找父目录inode和最后组件名
struct inode* nameiparent(char *path, char *name) {
  return namex(path, 1, name);
}
