#include <cstdio>
struct Tally {
    int sum;
    template <class T> int scaled(const T &v) const { return v * 3 + sum; }
    template <class T> static int bad(T v) { return scaled(v) + 1; }
};
int main() {
    std::printf("%d\n", Tally::bad(4));
    return 0;
}
