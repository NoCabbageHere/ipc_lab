#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include "ipc_common.h"

#define FIFO1 "/tmp/fifo1"
#define FIFO2 "/tmp/fifo2"

typedef struct {
    int fd_read;
    int fd_write;
} fifo_ctx_t;

void* fifo_server_init(void) {
    fifo_ctx_t *ctx = malloc(sizeof(fifo_ctx_t));
    if (!ctx) return NULL;

    // 删除可能存在的旧管道文件
    unlink(FIFO1);
    unlink(FIFO2);

    // 创建两个管道
    if (mkfifo(FIFO1, 0666) == -1 && errno != EEXIST) {
        perror("mkfifo1");
        free(ctx);
        return NULL;
    }
    if (mkfifo(FIFO2, 0666) == -1 && errno != EEXIST) {
        perror("mkfifo2");
        free(ctx);
        return NULL;
    }

    // 服务端：从FIFO1读，向FIFO2写
    ctx->fd_read = open(FIFO1, O_RDONLY);
    ctx->fd_write = open(FIFO2, O_WRONLY);
    if (ctx->fd_read == -1 || ctx->fd_write == -1) {
        perror("open fifo");
        if (ctx->fd_read > 0) close(ctx->fd_read);
        if (ctx->fd_write > 0) close(ctx->fd_write);
        free(ctx);
        return NULL;
    }
    return ctx;
}

void* fifo_client_init(void) {
    fifo_ctx_t *ctx = malloc(sizeof(fifo_ctx_t));
    if (!ctx) return NULL;

    // 客户端：向FIFO1写，从FIFO2读
    ctx->fd_write = open(FIFO1, O_WRONLY);
    ctx->fd_read = open(FIFO2, O_RDONLY);
    if (ctx->fd_read == -1 || ctx->fd_write == -1) {
        perror("open fifo");
        if (ctx->fd_read > 0) close(ctx->fd_read);
        if (ctx->fd_write > 0) close(ctx->fd_write);
        free(ctx);
        return NULL;
    }
    return ctx;
}

int fifo_send(void *ctx, void *data, size_t len) {
    fifo_ctx_t *c = (fifo_ctx_t*)ctx;
    char *ptr = (char*)data;
    size_t remaining = len;
    while (remaining > 0) {
        ssize_t ret = write(c->fd_write, ptr, remaining);
        if (ret <= 0) {
            perror("fifo_send write");
            return -1;
        }
        ptr += ret;
        remaining -= ret;
    }
    return 0;
}

int fifo_recv(void *ctx, void *buf, size_t len) {
    fifo_ctx_t *c = (fifo_ctx_t*)ctx;
    char *ptr = (char*)buf;
    size_t remaining = len;
    while (remaining > 0) {
        ssize_t ret = read(c->fd_read, ptr, remaining);
        if (ret <= 0) {
            perror("fifo_recv read");
            return -1;
        }
        ptr += ret;
        remaining -= ret;
    }
    return 0;
}

int fifo_recv_with_type(void *ctx, void *buf, size_t len, long type) {
    // FIFO不支持消息类型，直接普通接收
    return fifo_recv(ctx, buf, len);
}

void fifo_cleanup(void *ctx, int is_server) {
    fifo_ctx_t *c = (fifo_ctx_t*)ctx;
    if (c) {
        if (c->fd_read > 0) close(c->fd_read);
        if (c->fd_write > 0) close(c->fd_write);
        if (is_server) {
            unlink(FIFO1);
            unlink(FIFO2);
        }
        free(c);
    }
}

ipc_ops_t fifo_ops = {
    .init_server = fifo_server_init,
    .init_client = fifo_client_init,
    .send = fifo_send,
    .recv = fifo_recv,
    .recv_with_type = fifo_recv_with_type,
    .cleanup = fifo_cleanup
};
