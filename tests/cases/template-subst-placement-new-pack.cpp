#include <cstdio>
#include <new>
#include <utility>

struct Two { Two(int x, long y) : a(x), b(y) {} int a; long b; };
struct Three { Three(int x, const char *y, double z) : a(x), s(y), d(z) {} int a; const char *s; double d; };
struct Zero { Zero() : a(7) {} int a; };
template <class T, class... A> T *make(void *at, A &&... a) { return new (at) T(std::forward<A>(a)...); }

int main() {
    alignas(Two) char b1[sizeof(Two)];
    alignas(Three) char b2[sizeof(Three)];
    alignas(Zero) char b3[sizeof(Zero)];
    Two *t = make<Two>(b1, 3, 40L);
    Three *h = make<Three>(b2, 5, "hi", 2.5);
    Zero *z = make<Zero>(b3);
    std::printf("%d %ld %d %s %g %d\n", t->a, t->b, h->a, h->s, h->d, z->a);
    return 0;
}
