#include <cstdio>
struct Walker {
    int total;
    template <class T, class U> int both(T a, U b = U()) const { return total + static_cast<int>(a) + static_cast<int>(b); }
};
int main() {
    Walker w = { 3 };
    std::printf("%d %d\n", w.both(1, 2.5), w.both<char, short>('a'));
    return 0;
}
