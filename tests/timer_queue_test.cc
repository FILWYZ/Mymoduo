// tests/timer_queue_test.cc
// 验证 EventLoop 的定时器能力：runAfter / runEvery / cancel
#include "EventLoop.h"
#include <cassert>
#include <iostream>

int main() {
    // ---- 1. runAfter：一次性定时器，到点只触发一次 ----
    {
        EventLoop loop;
        int fired = 0;
        loop.runAfter(0.02, [&] { ++fired; });
        loop.runAfter(0.06, [&] { ++fired; loop.quit(); });
        loop.loop();
        assert(fired == 2);
        std::cout << "[timer] runAfter OK, fired=" << fired << std::endl;
    }

    // ---- 2. runEvery：周期定时器，能被 cancel 及时停止 ----
    {
        EventLoop loop;
        int fired = 0;
        int64_t id = loop.runEvery(0.02, [&] { ++fired; });
        loop.runAfter(0.11, [&] {
            loop.cancel(id);
            loop.quit();
        });
        loop.loop();
        // 0.02s 间隔，0.11s 内大约触发 5 次；给足下限容忍定时抖动
        assert(fired >= 3);
        std::cout << "[timer] runEvery OK, fired=" << fired << std::endl;
    }

    // ---- 3. cancel：提前取消的一次性定时器不会触发 ----
    {
        EventLoop loop;
        int fired = 0;
        int64_t id = loop.runAfter(0.05, [&] { ++fired; });
        loop.cancel(id); // 尚未到期就取消
        loop.runAfter(0.10, [&] { loop.quit(); });
        loop.loop();
        assert(fired == 0);
        std::cout << "[timer] cancel OK, fired=" << fired << std::endl;
    }

    std::cout << "timer_queue_test: all passed" << std::endl;
    return 0;
}
