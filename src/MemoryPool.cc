// src/MemoryPool.cc
#include "MemoryPool.h"
#include <cstdlib>

MemoryPool& MemoryPool::instance() {
    static MemoryPool pool;
    return pool;
}

// thread_local 缓存：每个线程一份，生命周期与线程一致
MemoryPool::ThreadCache& MemoryPool::threadCache() {
    static thread_local ThreadCache cache;
    return cache;
}

// 线程退出时把本地缓存归还中央池，避免内存滞留在线程的私有链表里
MemoryPool::ThreadCache::~ThreadCache() {
    MemoryPool& pool = instance();
    for (size_t i = 0; i < kBucketCount; ++i) {
        if (!lists[i].empty()) {
            pool.returnToCentral(i, lists[i], lists[i].size);
        }
    }
}

size_t MemoryPool::sizeClassIndex(size_t n) {
    size_t aligned = (n + kAlign - 1) & ~(kAlign - 1); // 向上对齐到 8
    if (aligned < kAlign) {
        aligned = kAlign;
    }
    return aligned / kAlign - 1; // 8 -> 0, 16 -> 1, ...
}

void* MemoryPool::allocate(size_t n) {
    if (n > kMaxSmallSize) {
        return ::malloc(n); // 大对象直接走系统
    }

    size_t index = sizeClassIndex(n);
    ThreadCache& cache = threadCache();
    FreeList& list = cache.lists[index];

    if (list.empty()) {
        // 本地空，向中央池批量补充（一次 64 块），摊薄跨线程锁竞争
        MemoryPool& pool = instance();
        const size_t batch = 64;
        for (size_t i = 0; i < batch; ++i) {
            void* p = pool.refillFromCentral(index);
            if (p == nullptr) {
                break;
            }
            list.push(p);
        }
    }

    if (list.empty()) {
        return nullptr; // 极端 OOM
    }
    return list.pop();
}

void MemoryPool::deallocate(void* p, size_t n) {
    if (p == nullptr) {
        return;
    }
    if (n > kMaxSmallSize) {
        ::free(p);
        return;
    }

    size_t index = sizeClassIndex(n);
    ThreadCache& cache = threadCache();
    FreeList& list = cache.lists[index];

    list.push(p);

    // 本地块数超过阈值，归还一半给中央池，避免内存长期滞留在单个线程
    if (list.size > 128) {
        instance().returnToCentral(index, list, list.size / 2);
    }
}

// 中央池：优先从现成空闲链表给，否则 malloc 一大块切成小块
void* MemoryPool::refillFromCentral(size_t index) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!central_[index].empty()) {
        return central_[index].pop();
    }

    size_t blockSize = (index + 1) * kAlign;
    size_t chunkCount = 64;
    char* chunk = static_cast<char*>(::malloc(blockSize * chunkCount));
    if (chunk == nullptr) {
        return nullptr;
    }
    chunks_.push_back(chunk);

    // 首块直接返回，其余块挂到中央空闲链表
    for (size_t i = 1; i < chunkCount; ++i) {
        central_[index].push(chunk + i * blockSize);
    }
    return chunk;
}

// 中央池回收：把 list 里的 count 个块归还给中央池
void MemoryPool::returnToCentral(size_t index, FreeList& list, size_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t i = 0; i < count && !list.empty(); ++i) {
        central_[index].push(list.pop());
    }
}
