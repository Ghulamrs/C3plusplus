#include <cstdio>
#include <new>
#include <utility>

struct Two { Two(int x, long y) : a(x), b(y) {} int a; long b; };
template <class T, class... A> void build(T *items, int n, A &&... a) { new (items + n) T(std::forward<A>(a)...); }

int main() {
    alignas(Two) char buf[2 * sizeof(Two)];
    Two *t = reinterpret_cast<Two *>(buf);
    build(t, 0, 3, 40L);
    build(t, 1, 5, 60L);
    std::printf("%d %ld %d %ld\n", t[0].a, t[0].b, t[1].a, t[1].b);
    return 0;
}
