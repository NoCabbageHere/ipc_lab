#ifndef IPC_COMMON_H
#define IPC_COMMON_H

#include <stddef.h>

// IPC类型枚举
typedef enum {
    IPC_FIFO,
    IPC_MSGQ,
    IPC_SHM,
    IPC_UNIX_SOCK
} ipc_type_t;

// 统一的操作函数表
typedef struct {
    void* (*init_server)(void);                // 服务端初始化
    void* (*init_client)(void);                // 客户端初始化
    int   (*send)(void *ctx, void *data, size_t len);      // 发送数据
    int   (*recv)(void *ctx, void *buf, size_t len);       // 接收数据
    int   (*recv_with_type)(void *ctx, void *buf, size_t len, long type); // 带类型接收（消息队列用）
    void  (*cleanup)(void *ctx, int is_server);            // 清理资源
} ipc_ops_t;

// 四种机制的ops结构体声明
extern ipc_ops_t fifo_ops;
extern ipc_ops_t msgq_ops;
extern ipc_ops_t shm_ops;
extern ipc_ops_t unix_ops;

#endif
