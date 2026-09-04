// tests/memory_pool_test.cc
// 验证 MemoryPool 的分配/释放、对齐、块复用、大对象回退
#include "MemoryPool.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

int main() {
    // ---- 1. 各尺寸分配/释放往返，且写满不会越界 ----
    {
        const size_t sizes[] = {1, 7, 8, 16, 64, 100, 512, 4096};
        for (size_t sz : sizes) {
            void* p = MemoryPool::allocate(sz);
            assert(p != nullptr);
            std::memset(p, 0xAB, sz);
            MemoryPool::deallocate(p, sz);
        }
        std::cout << "[memory_pool] round-trip sizes OK" << std::endl;
    }

    // ---- 2. 对齐：任何小对象首地址都 8 字节对齐 ----
    {
        for (size_t sz : {1, 3, 5, 9, 17, 100, 4096}) {
            void* p = MemoryPool::allocate(sz);
            assert(p != nullptr);
            assert((reinterpret_cast<uintptr_t>(p) % MemoryPool::kAlign) == 0);
            MemoryPool::deallocate(p, sz);
        }
        std::cout << "[memory_pool] alignment OK" << std::endl;
    }

    // ---- 3. 块复用：LIFO 空闲链表，释放后立刻再分配应得到同一块 ----
    {
        const size_t sz = 24; // 用一个此前未触及的 size class，保证走本地缓存命中路径
        void* a = MemoryPool::allocate(sz);
        std::memset(a, 0xCD, sz);
        MemoryPool::deallocate(a, sz);
        void* b = MemoryPool::allocate(sz);
        assert(a == b);
        MemoryPool::deallocate(b, sz);
        std::cout << "[memory_pool] free-list reuse OK" << std::endl;
    }

    // ---- 4. 大对象（> 4096）直接回退到 malloc/free ----
    {
        void* big = MemoryPool::allocate(10000);
        assert(big != nullptr);
        std::memset(big, 0, 10000);
        MemoryPool::deallocate(big, 10000);
        std::cout << "[memory_pool] large-object fallback OK" << std::endl;
    }

    // ---- 5. 批量压力：大量小对象分配后逐个释放，不崩溃 ----
    {
        std::vector<void*> ptrs;
        for (int i = 0; i < 10000; ++i) {
            ptrs.push_back(MemoryPool::allocate(32));
        }
        for (void* p : ptrs) {
            MemoryPool::deallocate(p, 32);
        }
        std::cout << "[memory_pool] stress 10000 blocks OK" << std::endl;
    }

    std::cout << "memory_pool_test: all passed" << std::endl;
    return 0;
}
