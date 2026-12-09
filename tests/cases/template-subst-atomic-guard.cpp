// R5 (m8r5e52): <atomic>'s `lock_guard<mutex> h(m_);` - a by-value local of a class the read named over its parameter, built
// by an explicit constructor through `(e)` (direct-initialisation), made where it is declared.
#include <atomic>
#include <cstdio>

int main() {
    std::atomic<int> a(3);
    std::atomic<long long> b(5);
    a.store(4);
    b.store(7);
    int e = 4;
    const bool s = a.compare_exchange_strong(e, 9);
    const int was = a.load();
    const int old = a.exchange(2);
    printf("%d %lld %d %d\n", was, b.load(), s ? 1 : 0, old);
    a.fetch_add(5);
    b.fetch_sub(2);
    printf("%d %lld\n", a.load(), static_cast<long long>(b));
    return 0;
}
