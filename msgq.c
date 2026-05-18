#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <signal.h>
#include <errno.h>
#include "ipc_common.h"

#define MSGQ_KEY 0x1234

// 消息结构：类型 + 整数数据
#define MAX_MSG_SIZE 8192   // 系统默认单条消息最大字节数
typedef struct {
    long mtype;
    char mtext[MAX_MSG_SIZE];
} msgbuf_t;

static int msgqid = -1;

// 服务器信号处理函数（删除消息队列）
static void msgq_cleanup_handler(int sig) {
    if (msgqid != -1) {
        msgctl(msgqid, IPC_RMID, NULL);
        printf("\n[Server] Message queue removed.\n");
    }
    exit(0);
}

void* msgq_server_init(void) {
    msgqid = msgget(MSGQ_KEY, IPC_CREAT | 0666);
    if (msgqid == -1) {
        perror("msgget server");
        return NULL;
    }
    // 捕捉SIGINT (Ctrl+C) 以便删除消息队列
    signal(SIGINT, msgq_cleanup_handler);
    return &msgqid;
}

void* msgq_client_init(void) {
    msgqid = msgget(MSGQ_KEY, 0);
    if (msgqid == -1) {
        perror("msgget client");
        return NULL;
    }
    return &msgqid;
}

int msgq_send(void *ctx, void *data, size_t len) {
    int qid = *(int*)ctx;
    if (len > MAX_MSG_SIZE) {
        fprintf(stderr, "msgq_send: message too large (%zu > %d)\n", len, MAX_MSG_SIZE);
        return -1;
    }
    msgbuf_t msg;
    msg.mtype = *(long*)data;                     // 前8字节是消息类型
    memcpy(msg.mtext, (char*)data + sizeof(long), len);   // 复制实际数据
    return msgsnd(qid, &msg, len, 0);
}

int msgq_recv(void *ctx, void *buf, size_t len) {
    // 本函数默认接收任意类型（type=0）
    return msgq_recv_with_type(ctx, buf, len, 0);
}

int msgq_recv_with_type(void *ctx, void *buf, size_t len, long type) {
    int qid = *(int*)ctx;
    msgbuf_t msg;
    ssize_t ret = msgrcv(qid, &msg, MAX_MSG_SIZE, type, 0);
    if (ret == -1) {
        perror("msgrcv");
        return -1;
    }
    // 将接收到的数据写回 buf：前8字节为 mtype，后面为数据
    *(long*)buf = msg.mtype;
    // 注意：ret 是实际接收到的数据字节数，不能超过 len
    if ((size_t)ret > len) ret = len;
    memcpy((char*)buf + sizeof(long), msg.mtext, ret);
    return 0;
}

void msgq_cleanup(void *ctx, int is_server) {
    if (is_server && msgqid != -1) {
        msgctl(msgqid, IPC_RMID, NULL);
        printf("[Server] Message queue destroyed.\n");
    }
    // 客户端不删除队列，由服务器负责
}

ipc_ops_t msgq_ops = {
    .init_server = msgq_server_init,
    .init_client = msgq_client_init,
    .send = msgq_send,
    .recv = msgq_recv,
    .recv_with_type = msgq_recv_with_type,
    .cleanup = msgq_cleanup
};
