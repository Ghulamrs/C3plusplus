#include <cstdio>
struct Tally {
    int sum;
    template <class T> void add(const T &v) { sum += v; }
    template <class T> int scaled(const T &v) const { return v * 3; }
    template <class T> int bad(const T &v) const { add(v); return scaled(v); }
};
int main() {
    Tally t; t.sum = 1;
    std::printf("%d\n", t.bad(4));
    return 0;
}
