#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include "ipc_common.h"

// 获取当前时间(ms)
double get_time_ms() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// 性能测试函数（服务端）
void performance_test_server(ipc_ops_t *ops, size_t data_sizes[], int num_sizes) {
    void *ctx = ops->init_server();
    if (!ctx) {
        fprintf(stderr, "Server init failed\n");
        return;
    }

    char *buf = malloc(1024 * 1024);  // 最大1M缓冲区
    if (!buf) {
        perror("malloc");
        ops->cleanup(ctx, 1);
        return;
    }

    printf("\n========== Performance Test (Server) ==========\n");
    printf("DataSize   AvgLatency(ms)   Throughput(MB/s)\n");
    printf("-----------------------------------------------\n");

    for (int i = 0; i < num_sizes; i++) {
        size_t sz = data_sizes[i];
        double total_latency = 0;

        for (int iter = 0; iter < 1000; iter++) {
            double start = get_time_ms();
            // 接收客户端数据
            if (ops->recv(ctx, buf, sz) != 0) {
                fprintf(stderr, "recv error at size %zu\n", sz);
                break;
            }
            // 回显
            if (ops->send(ctx, buf, sz) != 0) {
                fprintf(stderr, "send error at size %zu\n", sz);
                break;
            }
            double end = get_time_ms();
            total_latency += (end - start);
        }

        double avg_latency = total_latency / 1000.0;
        // 吞吐量 = (发送+接收的总字节数) / 总时间 = (2*sz*1000) / (total_latency/1000) 字节/秒, 转MB/s
        double total_bytes_mb = (2.0 * sz * 1000) / (1024.0 * 1024.0);
        double total_time_sec = total_latency / 1000.0;
        double throughput = total_bytes_mb / total_time_sec;

        printf("%-8zu   %-12.3f   %.2f\n", sz, avg_latency, throughput);
        fflush(stdout);
    }

    free(buf);
    ops->cleanup(ctx, 1);
}

// 客户端性能测试（配合服务端）
void performance_test_client(ipc_ops_t *ops, size_t data_sizes[], int num_sizes) {
    void *ctx = ops->init_client();
    if (!ctx) {
        fprintf(stderr, "Client init failed\n");
        return;
    }

    char *send_buf = malloc(1024 * 1024);
    char *recv_buf = malloc(1024 * 1024);
    if (!send_buf || !recv_buf) {
        perror("malloc");
        if (send_buf) free(send_buf);
        if (recv_buf) free(recv_buf);
        ops->cleanup(ctx, 0);
        return;
    }

    // 填充测试数据
    memset(send_buf, 'A', 1024*1024);

    for (int i = 0; i < num_sizes; i++) {
        size_t sz = data_sizes[i];
        for (int iter = 0; iter < 1000; iter++) {
            // 发送
            if (ops->send(ctx, send_buf, sz) != 0) {
                fprintf(stderr, "client send error at size %zu\n", sz);
                break;
            }
            // 接收回显
            if (ops->recv(ctx, recv_buf, sz) != 0) {
                fprintf(stderr, "client recv error at size %zu\n", sz);
                break;
            }
        }
    }

    free(send_buf);
    free(recv_buf);
    ops->cleanup(ctx, 0);
}

// 简单功能测试（验证双向通信）
void basic_test(ipc_ops_t *ops, int is_server) {
    void *ctx;
    char buf[256];

    if (is_server) {
        ctx = ops->init_server();
        if (!ctx) {
            fprintf(stderr, "Server init failed\n");
            return;
        }
        printf("Server waiting for message...\n");
        if (ops->recv(ctx, buf, sizeof(buf)) == 0) {
            printf("Server received: %s\n", buf);
            strcpy(buf, "Hello from server");
            ops->send(ctx, buf, strlen(buf)+1);
        }
        ops->cleanup(ctx, 1);
    } else {
        ctx = ops->init_client();
        if (!ctx) {
            fprintf(stderr, "Client init failed\n");
            return;
        }
        strcpy(buf, "Hello from client");
        ops->send(ctx, buf, strlen(buf)+1);
        ops->recv(ctx, buf, sizeof(buf));
        printf("Client received: %s\n", buf);
        ops->cleanup(ctx, 0);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <fifo|msgq|shm|unix> <server|client|perf_server|perf_client>\n", argv[0]);
        fprintf(stderr, "Examples:\n");
        fprintf(stderr, "  %s fifo server\n", argv[0]);
        fprintf(stderr, "  %s fifo client\n", argv[0]);
        fprintf(stderr, "  %s msgq perf_server   # run performance test as server\n", argv[0]);
        fprintf(stderr, "  %s msgq perf_client   # run performance test as client\n", argv[0]);
        return 1;
    }

    ipc_ops_t *ops = NULL;
    if (strcmp(argv[1], "fifo") == 0) ops = &fifo_ops;
    else if (strcmp(argv[1], "msgq") == 0) ops = &msgq_ops;
    else if (strcmp(argv[1], "shm") == 0) ops = &shm_ops;
    else if (strcmp(argv[1], "unix") == 0) ops = &unix_ops;
    else {
        fprintf(stderr, "Unknown IPC type: %s\n", argv[1]);
        return 1;
    }

    char *mode = argv[2];
    // 定义测试数据包大小
    size_t sizes[] = {1, 64, 1024};  // 1B,64B,1KB
    int num_sizes = sizeof(sizes)/sizeof(sizes[0]);

    if (strcmp(mode, "server") == 0) {
        basic_test(ops, 1);
    } else if (strcmp(mode, "client") == 0) {
        basic_test(ops, 0);
    } else if (strcmp(mode, "perf_server") == 0) {
        performance_test_server(ops, sizes, num_sizes);
    } else if (strcmp(mode, "perf_client") == 0) {
        performance_test_client(ops, sizes, num_sizes);
    } else {
        fprintf(stderr, "Unknown mode: %s\n", mode);
        return 1;
    }

    return 0;
}
