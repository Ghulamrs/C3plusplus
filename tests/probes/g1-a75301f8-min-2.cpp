#include <cstdio>
#include <unordered_map>
template <class E> long long ops(const E &e) {
    std::unordered_map<int, long long> um;
    um[1] = e * 100000LL;
    return um[1];
}
int main() {
    std::printf("%lld\n", ops(3));
    return 0;
}
