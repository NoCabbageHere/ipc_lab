#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include "ipc_common.h"

#define SOCKET_PATH "/tmp/unix_socket"

typedef struct {
    int sockfd;
    int acceptfd;   // 服务端accept后的连接套接字
    int is_server;
} socket_ctx_t;

void* unix_server_init(void) {
    socket_ctx_t *ctx = malloc(sizeof(socket_ctx_t));
    if (!ctx) return NULL;
    memset(ctx, 0, sizeof(socket_ctx_t));
    ctx->is_server = 1;

    // 删除残留的套接字文件
    unlink(SOCKET_PATH);

    // 创建Unix域流式套接字
    ctx->sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (ctx->sockfd == -1) {
        perror("socket");
        free(ctx);
        return NULL;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path)-1);

    // 绑定地址
    if (bind(ctx->sockfd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(ctx->sockfd);
        free(ctx);
        return NULL;
    }

    // 监听
    if (listen(ctx->sockfd, 5) == -1) {
        perror("listen");
        close(ctx->sockfd);
        free(ctx);
        return NULL;
    }

    // 接受客户端连接（阻塞）
    ctx->acceptfd = accept(ctx->sockfd, NULL, NULL);
    if (ctx->acceptfd == -1) {
        perror("accept");
        close(ctx->sockfd);
        free(ctx);
        return NULL;
    }

    return ctx;
}

void* unix_client_init(void) {
    socket_ctx_t *ctx = malloc(sizeof(socket_ctx_t));
    if (!ctx) return NULL;
    memset(ctx, 0, sizeof(socket_ctx_t));
    ctx->is_server = 0;

    ctx->sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (ctx->sockfd == -1) {
        perror("socket client");
        free(ctx);
        return NULL;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path)-1);

    if (connect(ctx->sockfd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(ctx->sockfd);
        free(ctx);
        return NULL;
    }

    return ctx;
}

int unix_send(void *ctx, void *data, size_t len) {
    socket_ctx_t *c = (socket_ctx_t*)ctx;
    int fd = c->is_server ? c->acceptfd : c->sockfd;
    char *ptr = (char*)data;
    size_t remaining = len;
    while (remaining > 0) {
        ssize_t ret = write(fd, ptr, remaining);
        if (ret <= 0) {
            perror("unix_send write");
            return -1;
        }
        ptr += ret;
        remaining -= ret;
    }
    return 0;
}

int unix_recv(void *ctx, void *buf, size_t len) {
    socket_ctx_t *c = (socket_ctx_t*)ctx;
    int fd = c->is_server ? c->acceptfd : c->sockfd;
    char *ptr = (char*)buf;
    size_t remaining = len;
    while (remaining > 0) {
        ssize_t ret = read(fd, ptr, remaining);
        if (ret <= 0) {
            perror("unix_recv read");
            return -1;
        }
        ptr += ret;
        remaining -= ret;
    }
    return 0;
}

int unix_recv_with_type(void *ctx, void *buf, size_t len, long type) {
    return unix_recv(ctx, buf, len);
}

void unix_cleanup(void *ctx, int is_server) {
    socket_ctx_t *c = (socket_ctx_t*)ctx;
    if (c) {
        if (c->acceptfd > 0) close(c->acceptfd);
        if (c->sockfd > 0) close(c->sockfd);
        if (is_server) {
            unlink(SOCKET_PATH);
        }
        free(c);
    }
}

ipc_ops_t unix_ops = {
    .init_server = unix_server_init,
    .init_client = unix_client_init,
    .send = unix_send,
    .recv = unix_recv,
    .recv_with_type = unix_recv_with_type,
    .cleanup = unix_cleanup
};
