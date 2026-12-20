#include <cstdio>
template <int N> struct Tag { enum { v = N }; };
template <class T> struct B {
    static const int N = sizeof(T) * 2;
    int tag() const { return Tag<N>::v; }
    int en() const { enum { M = N + 1 }; return M; }
    int buf() const { char b[N + 1]; return (int)sizeof(b); }
    int run() const { return N * 3 + 1; }
};
template <class T> void show(const char *n) {
    B<T> b;
    std::printf("%s %d %d %d %d\n", n, b.tag(), b.en(), b.buf(), b.run());
}
int main() { show<char>("char"); show<short>("short"); show<double>("double"); }
