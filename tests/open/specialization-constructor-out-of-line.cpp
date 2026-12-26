// A constructor of an explicit specialization defined out of line, [temp.expl.spec]/5: no `template <>` before it.
#include <cstdio>
template <class T> struct Box { T v; int n; };
template <> struct Box<long> {
    long v; int n;
    Box(long a, int b);
};
Box<long>::Box(long a, int b) : v(a * 10), n(b * 10) {}
int main() {
    Box<long> b(3, 4);
    std::printf("%d %d\n", static_cast<int>(b.v), b.n);
    return 0;
}
