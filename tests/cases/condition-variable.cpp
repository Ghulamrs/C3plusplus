// <condition_variable>: a producer hands values to a consumer one at a time, each side waking the other,
// and a timed wait that nothing wakes runs out.
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

int main() {
    std::mutex m;
    std::condition_variable ready, taken;
    int slot = 0;
    bool full = false, done = false;
    long sum = 0;
    std::thread consumer([&] {
        std::unique_lock<std::mutex> hold(m);
        for (;;) {
            ready.wait(hold, [&] { return full || done; });
            if (!full) return;
            sum += slot;
            full = false;
            taken.notify_one();
        }
    });
    for (int i = 1; i <= 100; i++) {
        std::unique_lock<std::mutex> hold(m);
        taken.wait(hold, [&] { return !full; });
        slot = i;
        full = true;
        ready.notify_one();
    }
    {
        std::unique_lock<std::mutex> hold(m);
        taken.wait(hold, [&] { return !full; });
        done = true;
    }
    ready.notify_all();
    consumer.join();
    std::printf("%ld\n", sum);

    std::unique_lock<std::mutex> hold(m);
    const std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    const bool woke = ready.wait_for(hold, std::chrono::milliseconds(30), [] { return false; });
    const long long waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
    std::printf("%d %d\n", woke, waited >= 25);
    std::printf("%d\n", ready.wait_for(hold, std::chrono::milliseconds(0)) == std::cv_status::timeout);
    return 0;
}
