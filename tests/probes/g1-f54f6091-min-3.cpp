#include <cstdio>
#include <vector>
template <class E> long long freeFn(const E &s) {
    std::vector<int> w(5, 3);
    return static_cast<long long>(w.size()) + s;
}
static int one(int x) { return x; }
int main() {
    std::printf("%lld %d\n", freeFn(2), one(4));
    return 0;
}
