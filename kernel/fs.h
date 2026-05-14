#ifndef FS_H
#define FS_H

#include "types.h"
#include "proc.h"

// 文件系统魔数
#define FSMAGIC 0x10203040

// 磁盘布局：[引导块|超级块|日志块|inode块|位图块|数据块]

// 磁盘inode结构
struct dinode {
  short type;           // 文件类型
  short major;          // 主设备号
  short minor;          // 次设备号
  short nlink;          // 链接数
  uint size;            // 文件大小（字节）
  uint addrs[13];       // 数据块地址（12个直接，1个间接）
};

// 内存inode结构
struct inode {
  uint dev;             // 设备号
  uint inum;            // inode编号
  int ref;              // 引用计数
  struct spinlock lock; // 保护inode的锁
  int valid;            // inode是否已从磁盘读取
  
  short type;           // 磁盘inode的拷贝
  short major;
  short minor;
  short nlink;
  uint size;
  uint addrs[13];       // 数据块地址
};

// 目录项结构
struct dirent {
  ushort inum;
  char name[DIRSIZ];
};

// 超级块结构
struct superblock {
  uint magic;           // 必须为FSMAGIC
  uint size;            // 文件系统大小（块）
  uint nblocks;         // 数据块数量
  uint ninodes;         // inode数量
  uint nlog;            // 日志块数量
  uint logstart;        // 第一个日志块
  uint inodestart;      // 第一个inode块
  uint bmapstart;       // 第一个位图块
};

// 文件类型
#define T_DIR  1   // 目录
#define T_FILE 2   // 文件
#define T_DEV  3   // 设备

// 每个块的inode数
#define IPB (BSIZE / sizeof(struct dinode))

// 块包含inode i
#define IBLOCK(i, sb) ((i) / IPB + sb.inodestart)

// 每个块的位置位数
#define BPB (BSIZE * 8)

// 包含块b的位图块
#define BBLOCK(b, sb) ((b) / BPB + sb.bmapstart)

// 每个inode的直接块数
#define NDIRECT 12
// 每个间接块的指针数
#define NINDIRECT (BSIZE / sizeof(uint))
// 最大文件大小（块）
#define MAXFILE (NDIRECT + NINDIRECT)

// 根目录的inode编号
#define ROOTINO 1

// 文件类型
struct file {
  enum { FD_NONE, FD_PIPE, FD_INODE, FD_DEVICE } type;
  int ref;              // 引用计数
  char readable;
  char writable;
  struct pipe *pipe;    // FD_PIPE
  struct inode *ip;     // FD_INODE和FD_DEVICE
  uint off;             // FD_INODE的偏移量
  short major;          // FD_DEVICE
};

// 设备驱动函数表
struct devsw {
  int (*read)(int, uint64, int);
  int (*write)(int, uint64, int);
};

// 全局变量声明
extern struct superblock sb;
extern struct devsw devsw[];

// 函数声明
void fsinit(int dev);
void iinit();
void ilock(struct inode*);
void iunlock(struct inode*);
struct inode* ialloc(uint dev, short type);
void iupdate(struct inode*);
// 移除 iget 声明，因为它在 fs.c 中是静态的
struct inode* idup(struct inode*);
void iput(struct inode*);
void iunlockput(struct inode*);
void stati(struct inode*, void*);
int readi(struct inode*, int, uint64, uint, uint);
int writei(struct inode*, int, uint64, uint, uint);
struct inode* namei(char*);
struct inode* nameiparent(char*, char*);
int dirlink(struct inode*, char*, uint);
struct inode* dirlookup(struct inode*, char*, uint*);

#endif
