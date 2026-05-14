#ifndef ERRNO_H
#define ERRNO_H

#include "syscall.h"
//定义错误码和错误处理机制，系统调用处理失败后返回错误码

// 全局错误码变量，每个线程都有自己的errno
extern int errno;

//根据错误码返回对应的错误描述字符串
const char *strerror(int errnum);

#endif 

