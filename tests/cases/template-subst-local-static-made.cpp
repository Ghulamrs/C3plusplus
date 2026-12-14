#include <cstdio>
template <class T> struct B {
    int idx(int k) const { static const int t[] = {10, 11, 12}; return t[k] + (int)sizeof(T); }
    int count() { static int n = 0; return ++n; }
};
template <class T> T next() { static T v = T(); v = v + 1; return v; }
int main() {
    B<char> b;
    B<int> c;
    b.count();
    b.count();
    c.count();
    next<int>();
    std::printf("%d %d %d %d %d %.1f\n", b.idx(1), c.idx(2), b.count(), c.count(), next<int>(), next<double>());
}
