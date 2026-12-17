#include <cstdio>

struct Tally {
    int sum;
    template <class T> void add(const T &v) { sum += v; }
    template <class T> void addTwice(const T &v) {
        add(v);
        add(v);
    }
    template <class T> int scaled(const T &v) const { return v * 3; }
    template <class T> int scaledPlus(const T &v) const { return scaled(v) + sum; }
    template <class T> static int square(T v) { return v * v; }
    template <class T> static int squarePlusOne(T v) { return square(v) + 1; }
};

int main() {
    Tally t;
    t.sum = 1;
    t.addTwice(4);
    t.addTwice(2L);
    std::printf("%d %d %d\n", t.sum, t.scaledPlus(5), Tally::squarePlusOne(6));
    return 0;
}
