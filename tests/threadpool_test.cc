// tests/threadpool_test.cc
// 验证 ThreadPool 的异步执行、返回值、异常传播
#include "ThreadPool.h"
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

int main() {
    ThreadPool pool(4);

    // ---- 1. 返回值的 future 能正确取回结果 ----
    {
        auto f = pool.submit([](int a, int b) { return a + b; }, 3, 4);
        assert(f.get() == 7);
        std::cout << "[threadpool] submit return value OK" << std::endl;
    }

    // ---- 2. 任务抛出的异常通过 future.get() 重新抛出 ----
    {
        auto f = pool.submit([]() -> int { throw std::runtime_error("boom"); });
        bool caught = false;
        try {
            f.get();
        } catch (const std::runtime_error& e) {
            caught = (std::string(e.what()) == "boom");
        }
        assert(caught);
        std::cout << "[threadpool] exception propagation OK" << std::endl;
    }

    // ---- 3. 批量任务并发执行，结果全部正确 ----
    {
        const int N = 1000;
        std::vector<std::future<int>> futures;
        futures.reserve(N);
        for (int i = 0; i < N; ++i) {
            futures.push_back(pool.submit([i] { return i * i; }));
        }
        for (int i = 0; i < N; ++i) {
            assert(futures[i].get() == i * i);
        }
        std::cout << "[threadpool] " << N << " tasks OK" << std::endl;
    }

    std::cout << "threadpool_test: all passed" << std::endl;
    return 0;
}
