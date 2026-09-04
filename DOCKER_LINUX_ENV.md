# Docker Linux Environment

这个项目依赖 Linux 的 `epoll`、`eventfd` 和 `accept4`，所以推荐在 Docker Linux 容器里编译运行。

## 启动环境

安装并启动 Docker Desktop 后，在项目目录执行：

```bash
cd /Users/filwyz/Documents/webserve/Mymoduo
docker compose build
docker compose run --service-ports mymoduo-dev
```

如果默认的 `ubuntu:24.04` 拉取失败，可以临时切换基础镜像源：

```bash
BASE_IMAGE=public.ecr.aws/docker/library/ubuntu:24.04 docker compose build
```

或者：

```bash
BASE_IMAGE=mirror.ccs.tencentyun.com/library/ubuntu:24.04 docker compose build
```

如果某个镜像源返回 `401 Unauthorized`，说明该源当前不允许匿名拉取这个镜像，换下一个即可。

进入容器后：

```bash
make
./bin/rpc_server
```

另开一个本机终端，进入同一个容器运行客户端：

```bash
cd /Users/filwyz/Documents/webserve/Mymoduo
docker compose exec mymoduo-dev ./bin/rpc_client
```

也可以使用 compose 里的独立 RPC 服务。先编译：

```bash
docker compose run --rm mymoduo-dev make
```

启动服务端：

```bash
docker compose up rpc-server
```

服务端容器内部仍然监听 `8080`，宿主机映射端口是 `18080`，这样可以避开本机已有的 `8080` 占用。

另开终端运行客户端：

```bash
docker compose run --rm rpc-client
```

这里客户端连接的是 `rpc-server:8080`。在 Docker 网络里，`127.0.0.1` 只代表当前容器自己，不代表另一个服务端容器。

预期输出：

```text
Calculator.Add(3 5) => 8
Echo.Repeat(hello reactor rpc) => hello reactor rpc
Calculator.Sub failed: method not found: Calculator.Sub
```

## 手动测试 TCP 端口

服务端启动后，也可以在容器里使用：

```bash
nc 127.0.0.1 8080
```

不过当前服务端使用的是二进制 RPC 协议，不是纯文本 echo，所以推荐使用 `./bin/rpc_client` 验证。
