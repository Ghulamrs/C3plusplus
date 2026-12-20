#include <cstdio>
#include <cstddef>
template <class T, int N = 4> struct Buf {
    static const int cap = N * (sizeof(T) > 2 ? 2 : 8);
    static const bool wide = sizeof(T) > sizeof(int);
    T data[cap];
    int n;
    Buf() : n(0) {}
    bool push(const T &v) { if (n == cap) return false; data[n++] = v; return true; }
    std::size_t room() const { return (cap - n) * sizeof(T); }
    std::size_t total() const { return sizeof(data) + sizeof(n) + (wide ? sizeof(T) : sizeof(int)); }
    int idx(const T *p) const { return (int)(((const char *)p - (const char *)data) / sizeof(T)) % cap; }
};
template <class T, int N> const int Buf<T, N>::cap;
template <class T, int N> const bool Buf<T, N>::wide;
typedef float S3;
int main() {
    Buf<char> a; Buf<double, 3> b; Buf<S3, 1> c; Buf<short, 2> d;
    for (int i = 0; i < 40; i++) { a.push((char)i); b.push(i); c.push(1.5f); d.push((short)i); }
    printf("%d %d %d %d\n", a.n, b.n, c.n, d.n);
    printf("%d %d %d %d\n", (int)a.room(), (int)b.room(), (int)c.room(), (int)d.room());
    printf("%d %d %d %d\n", (int)a.total(), (int)b.total(), (int)c.total(), (int)d.total());
    printf("%d %d %d %d\n", a.idx(&a.data[5]), b.idx(&b.data[5]), c.idx(&c.data[1]), d.idx(&d.data[15]));
    return 0;
}
