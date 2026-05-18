CC = gcc
CFLAGS = -Wall -Wextra -g
TARGET = ipc
OBJS = main.o fifo.o msgq.o shm.o unix_socket.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c ipc_common.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f $(OBJS) $(TARGET)

# 运行示例（需要打开两个终端）
run-fifo-server: $(TARGET)
	./$(TARGET) fifo server

run-fifo-client: $(TARGET)
	./$(TARGET) fifo client

run-msgq-server: $(TARGET)
	./$(TARGET) msgq server

run-msgq-client: $(TARGET)
	./$(TARGET) msgq client

run-shm-server: $(TARGET)
	./$(TARGET) shm server

run-shm-client: $(TARGET)
	./$(TARGET) shm client

run-unix-server: $(TARGET)
	./$(TARGET) unix server

run-unix-client: $(TARGET)
	./$(TARGET) unix client

# 性能测试（先起服务端，再起客户端，服务端会打印结果）
perf-fifo: $(TARGET)
	@echo "Start server in one terminal: ./ipc fifo perf_server"
	@echo "Then run client in another: ./ipc fifo perf_client"

.PHONY: all clean run-* perf-fifo
