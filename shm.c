#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <errno.h>
#include "ipc_common.h"

#define SHM_KEY 0x5678
#define SEM_KEY 0x5679
#define SHM_SIZE (2 * 1024 * 1024)   // 2MB，足够容纳 1MB
// 共享内存控制块
typedef struct {
    int shmid;
    int semid;
    void *shmaddr;
} shm_ctx_t;

// 信号量操作：P操作（-1）
static void sem_p(int semid) {
    struct sembuf sb = {0, -1, 0};
    if (semop(semid, &sb, 1) == -1) perror("semop P");
}

// V操作（+1）
static void sem_v(int semid) {
    struct sembuf sb = {0, 1, 0};
    if (semop(semid, &sb, 1) == -1) perror("semop V");
}

void* shm_server_init(void) {
    shm_ctx_t *ctx = malloc(sizeof(shm_ctx_t));
    if (!ctx) return NULL;

    // 创建共享内存
    ctx->shmid = shmget(SHM_KEY, SHM_SIZE, IPC_CREAT | 0666);
    if (ctx->shmid == -1) {
        perror("shmget");
        free(ctx);
        return NULL;
    }

    // 附加到进程地址空间
    ctx->shmaddr = shmat(ctx->shmid, NULL, 0);
    if (ctx->shmaddr == (void*)-1) {
        perror("shmat");
        free(ctx);
        return NULL;
    }

    // 创建信号量（用于同步读写）
    ctx->semid = semget(SEM_KEY, 1, IPC_CREAT | 0666);
    if (ctx->semid == -1) {
        perror("semget");
        shmctl(ctx->shmid, IPC_RMID, NULL);
        free(ctx);
        return NULL;
    }
    // 初始化信号量为0（表示共享内存初始无数据）
    semctl(ctx->semid, 0, SETVAL, 0);

    return ctx;
}

void* shm_client_init(void) {
    shm_ctx_t *ctx = malloc(sizeof(shm_ctx_t));
    if (!ctx) return NULL;

    // 获取共享内存（不创建）
    ctx->shmid = shmget(SHM_KEY, SHM_SIZE, 0);
    if (ctx->shmid == -1) {
        perror("shmget client");
        free(ctx);
        return NULL;
    }

    ctx->shmaddr = shmat(ctx->shmid, NULL, 0);
    if (ctx->shmaddr == (void*)-1) {
        perror("shmat client");
        free(ctx);
        return NULL;
    }

    // 获取信号量
    ctx->semid = semget(SEM_KEY, 1, 0);
    if (ctx->semid == -1) {
        perror("semget client");
        free(ctx);
        return NULL;
    }

    return ctx;
}

int shm_send(void *ctx, void *data, size_t len) {
    shm_ctx_t *c = (shm_ctx_t*)ctx;
    if (len > SHM_SIZE) len = SHM_SIZE;
    // 写数据到共享内存
    memcpy(c->shmaddr, data, len);
    // 写完后V操作，通知读进程
    sem_v(c->semid);
    return 0;
}

int shm_recv(void *ctx, void *buf, size_t len) {
    shm_ctx_t *c = (shm_ctx_t*)ctx;
    // 等待写进程写完（P操作）
    sem_p(c->semid);
    if (len > SHM_SIZE) len = SHM_SIZE;
    memcpy(buf, c->shmaddr, len);
    return 0;
}

int shm_recv_with_type(void *ctx, void *buf, size_t len, long type) {
    // 共享内存不支持类型，忽略type
    return shm_recv(ctx, buf, len);
}

void shm_cleanup(void *ctx, int is_server) {
    shm_ctx_t *c = (shm_ctx_t*)ctx;
    if (c) {
        // 分离共享内存
        if (c->shmaddr && c->shmaddr != (void*)-1)
            shmdt(c->shmaddr);
        if (is_server) {
            // 服务端负责删除共享内存和信号量
            shmctl(c->shmid, IPC_RMID, NULL);
            semctl(c->semid, 0, IPC_RMID);
        }
        free(c);
    }
}

ipc_ops_t shm_ops = {
    .init_server = shm_server_init,
    .init_client = shm_client_init,
    .send = shm_send,
    .recv = shm_recv,
    .recv_with_type = shm_recv_with_type,
    .cleanup = shm_cleanup
};
