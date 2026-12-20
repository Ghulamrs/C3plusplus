#include <cstdio>
struct Walker {
    int total;
    template <class T> int rec(T n) const { return n <= 0 ? 0 : static_cast<int>(n) + rec(n - 1); }
};
int main() {
    Walker w = { 3 };
    std::printf("%d\n", w.rec(4));
    return 0;
}
