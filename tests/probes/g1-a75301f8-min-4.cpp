#include <cstdio>
#include <unordered_map>
template <class E> int ops(const E &e) {
    std::unordered_map<int, int> um;
    um[1] = e;
    return um[1];
}
int main() {
    std::printf("%d\n", ops(3));
    return 0;
}
