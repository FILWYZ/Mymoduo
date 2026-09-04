// include/MemoryPool.h
#pragma once

#include <cstddef>
#include <mutex>
#include <vector>

// 固定大小块 + 空闲链表 + thread_local 缓存的内存池
// 目标：小对象频繁分配/释放时，减少 malloc 的系统调用与多线程堆锁竞争。
//
// 分层设计（参考 tcmalloc 的两级模型）：
//   ThreadCache (thread_local) —— 每线程独立空闲块链表，优先本地分配/释放，无锁
//   CentralPool (全局单例)      —— 受一把 mutex 保护，仅在线程缓存不足/过剩时批量交换
//
// 空闲块复用：块本身的前 8 字节存 next 指针，零额外元数据开销。
// 对齐：块按 8 字节对齐，配合线程本地隔离，降低伪共享影响。
class MemoryPool {
public:
    static constexpr size_t kMaxSmallSize = 4096; // 超过此大小直接走 malloc/free
    static constexpr size_t kAlign = 8;           // 对齐粒度（也保证块能装下 next 指针）

    static MemoryPool& instance();

    // 线程安全接口：内部路由到当前线程的 ThreadCache
    static void* allocate(size_t n);
    static void deallocate(void* p, size_t n);

private:
    MemoryPool() = default;
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;

    static constexpr size_t kBucketCount = kMaxSmallSize / kAlign; // 8 字节一档

    // 单个 size class 的空闲链表（头插法，用空闲块自身存 next）
    struct FreeList {
        void* head = nullptr;
        size_t size = 0;

        void push(void* p) {
            *static_cast<void**>(p) = head;
            head = p;
            ++size;
        }

        void* pop() {
            void* p = head;
            head = *static_cast<void**>(head);
            --size;
            return p;
        }

        bool empty() const { return head == nullptr; }
    };

    // 中央池按桶给/取（内部受 mutex_ 保护）
    void* refillFromCentral(size_t index);
    void returnToCentral(size_t index, FreeList& list, size_t count);

    // 每线程本地缓存；线程退出时析构，把本地块归还中央池
    struct ThreadCache {
        FreeList lists[kBucketCount];
        ~ThreadCache();
    };
    static ThreadCache& threadCache();

    static size_t sizeClassIndex(size_t n); // 请求大小 -> 桶下标

    std::mutex mutex_;
    FreeList central_[kBucketCount];
    std::vector<void*> chunks_; // 记录从系统 malloc 的大块，便于统一释放（演示用）
};
