#include <cstdio>
#include <vector>

template <class T> struct Bag {
    T items[4];
    int n;
    Bag() : n(0) {}
    void add(const T &v) { items[n++] = v; }
    template <class It> Bag(It first, It last) : n(0) { for (; first != last; ++first) add(*first); }
};

int main() {
    const char text[] = "abc";
    std::vector<unsigned char> v(text, text + 3);
    const int nums[] = { 300, -2, 7 };
    std::vector<long> w(nums, nums + 3);
    const double ds[] = { 1.9, -3.5 };
    std::vector<int> x(ds, ds + 2);
    const short ss[] = { 4, 5, 6 };
    Bag<double> b(ss, ss + 3);
    std::printf("%d %d %d | %ld %ld %ld | %d %d | %g %g %g %d\n", v[0], v[1], v[2], w[0], w[1], w[2], x[0], x[1], b.items[0], b.items[1], b.items[2], b.n);
    return 0;
}
