#include "../include/errno.h"

// 全局错误码变量，这个错误码是用户空间的副本，和内核空间中的errno不同
int errno = 0;

// 错误码字符串描述
const char *strerror(int errnum) {
    switch (errnum) {
        case 0:                                             //0：成功
            return "Success";                               
        case EINVAL:                                        //EINVAL：无效参数
            return "Invalid argument";                      
        case EFAULT:                                        //EFAULT:错误地址
            return "Bad address";
        case EPERM:                                         //EPERM:权限不足
            return "Permission denied";
        case ENOSYS:                                        //ENOSYS:功能未实现
            return "Function not implemented";
        case EAGAIN:                                        //EAGAIN：资源暂时不可用
            return "Resource temporarily unavailable";
        default:
            return "Unknown error";
    }
}

