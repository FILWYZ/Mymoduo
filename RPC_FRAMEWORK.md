# MyModuo RPC Framework

这个项目现在是一个基于 Reactor 的轻量级 RPC 框架示例。底层仍然使用原来的 `EventLoop + EPollPoller + Channel + TcpConnection + TcpServer`，上层新增了 RPC 协议、编解码器、服务注册和客户端调用。

## 目录变化

```text
include/
  RpcMessage.h    RPC 消息结构
  RpcCodec.h      RPC 编解码器，处理 TCP 粘包/拆包
  RpcServer.h     基于 TcpServer 的 RPC 服务端
  RpcClient.h     简单阻塞 RPC 客户端，用于演示调用

src/
  RpcCodec.cc
  RpcServer.cc
  RpcClient.cc

example/
  main.cc         RPC 服务端示例
  rpc_client.cc   RPC 客户端示例
```

## Reactor 如何承载 RPC

RPC 服务端不是重新写网络层，而是把业务挂到原有 Reactor 上：

```text
客户端连接
  -> Acceptor::handleRead()
  -> TcpServer::newConnection()
  -> TcpConnection 注册到某个 Sub EventLoop

客户端发送 RPC 请求
  -> EPollPoller::poll()
  -> Channel::handleEvent()
  -> TcpConnection::handleRead()
  -> RpcServer::onMessage()
  -> RpcCodec::decode()
  -> RpcServer::handleRequest()
  -> 用户注册的 handler
  -> RpcCodec::encode()
  -> TcpConnection::send()
```

所以 Reactor 负责高性能 IO，RPC 层只负责“怎么把字节流解释成一次方法调用”。

## 协议格式

每个 RPC 包都使用长度前缀，解决 TCP 粘包和拆包：

```text
+------------------+-------------------------------+
| 4 bytes body_len  | body                          |
+------------------+-------------------------------+
```

`body` 是二进制字段序列：

```text
uint64 request_id
uint8  type          0=request, 1=response, 2=error
str    service       uint32 length + bytes
str    method        uint32 length + bytes
str    payload       uint32 length + bytes
str    error         uint32 length + bytes
```

请求示例：

```text
service = Calculator
method  = Add
payload = "3 5"
```

服务端响应：

```text
type    = response
payload = "8"
```

如果方法不存在：

```text
type  = error
error = "method not found: Calculator.Sub"
```

## 服务端示例

[example/main.cc](example/main.cc) 注册了两个 RPC 方法：

```cpp
server.registerHandler("Calculator", "Add", add);
server.registerHandler("Echo", "Repeat", repeat);
```

`Calculator.Add` 的请求 payload 是两个整数：

```text
3 5
```

返回：

```text
8
```

`Echo.Repeat` 会原样返回 payload。

## 客户端示例

[example/rpc_client.cc](example/rpc_client.cc) 会发起三次调用：

```text
Calculator.Add("3 5")
Echo.Repeat("hello reactor rpc")
Calculator.Sub("8 2")
```

前两个成功，第三个会触发方法不存在的错误响应。

## 编译和运行

这个项目依赖 Linux 的 `epoll`、`eventfd`、`accept4`，需要在 Linux 环境运行。

编译：

```bash
make
```

启动服务端：

```bash
./bin/rpc_server
```

另开一个终端运行客户端：

```bash
./bin/rpc_client
```

预期客户端输出类似：

```text
Calculator.Add(3 5) => 8
Echo.Repeat(hello reactor rpc) => hello reactor rpc
Calculator.Sub failed: method not found: Calculator.Sub
```

## 学习重点

这个版本可以重点学习四件事：

1. Reactor 网络层和 RPC 业务层如何分层。
2. TCP 字节流为什么需要长度前缀协议。
3. `RpcServer` 如何把 `service.method` 分发到 C++ handler。
4. `TcpConnection::send()` 如何把 RPC 响应重新交给 Reactor 异步发送。

如果继续升级，可以加入请求超时、异步 future、连接池、protobuf、压测报告和 CMake/CI。

## Reactor 层新增模块（Route A 优化）

为让 Reactor 网络层更完整、更贴近生产级实现，底层新增了四个模块：

| 模块 | 文件 | 作用 |
|------|------|------|
| 定时器队列 | `include/TimerQueue.h` `src/TimerQueue.cc` | `timerfd` + `std::set`，把定时统一成 fd 事件，与 IO 事件在同一 epoll 循环分发 |
| 异步线程池 | `include/ThreadPool.h` | `std::packaged_task` + `std::future`，把 CPU 密集任务剥离出 IO 线程，异常可经 future 传播 |
| 内存池 | `include/MemoryPool.h` `src/MemoryPool.cc` | 固定大小块 + 空闲链表 + `thread_local` 两级缓存，小对象分配免锁 |
| 边缘触发 | `Channel.cc` 读事件加 `EPOLLET` | 读路径边缘触发，配合循环读到 `EAGAIN`，减少重复通知 |

同时增强了连接的健壮性：

- **`TcpConnection::handleRead` 循环读**：ET 模式下必须读到 `EAGAIN`/对端关闭才停，否则会丢事件。
- **写失败回收**：`sendInLoop`/`handleWrite` 遇到 `EPIPE`/`ECONNRESET` 主动 `handleClose()`，避免半死连接泄漏。
- **空闲连接超时**：`TcpServer::setIdleTimeoutSeconds()` 用 `runEvery` 周期扫描 `lastActiveMs`，超时 `forceClose()`。
- **`SIGPIPE` 屏蔽**：示例里 `signal(SIGPIPE, SIG_IGN)`，改由 `write` 返回 `EPIPE` 优雅处理。
- **`EMFILE` 兜底**：`Acceptor::handleRead` 用 idle-fd 技巧，fd 耗尽时临时腾位 accept 并立刻关闭新连接，避免监听 fd 忙轮询。

### EventLoop 定时器接口

```cpp
EventLoop loop;
loop.runAfter(0.5, [] { /* 0.5 秒后执行一次 */ });
int64_t id = loop.runEvery(1.0, [] { /* 每秒执行一次 */ });
loop.cancel(id); // 取消周期定时器
```

### ThreadPool 使用

```cpp
ThreadPool pool(4);
auto fut = pool.submit([](int a, int b) { return a + b; }, 3, 4);
int result = fut.get(); // 7，任务异常会在这里重新抛出
```

### 单测

```bash
make test        # 构建 bin/timer_queue_test / threadpool_test / memory_pool_test
./bin/timer_queue_test
./bin/threadpool_test
./bin/memory_pool_test
```

三个单测分别覆盖：定时器的一次性/周期/取消、线程池的返回值/异常传播/批量任务、内存池的对齐/块复用/大对象回退。
