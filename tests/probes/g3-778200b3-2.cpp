#include <cstdio>
#include <new>
#include <utility>
int cp = 0, mv = 0;
struct Cnt { int v; Cnt(int x) : v(x) {} Cnt(const Cnt &o) : v(o.v + 10) { cp++; } Cnt(Cnt &&o) : v(o.v + 100) { o.v = -1; mv++; } };
struct Item { int a; long b; double c; Item() : a(-1), b(-2), c(-3) {} Item(int x) : a(x), b(0), c(0) {} Item(int x, long y) : a(x), b(y), c(0) {} Item(int x, long y, double z) : a(x), b(y), c(z) {} Item(int w, int x, long y, double z) : a(w + x), b(y), c(z) {} Item(int v, int w, int x, long y, double z) : a(v + w + x), b(y), c(z) {} };
template <class T, class Tag = int> struct Box {
    alignas(16) char raw[6][32]; int n;
    Box() : n(0) {}
    T &operator[](int i) { return *reinterpret_cast<T *>(raw[i]); }
    template <class... A> T &emplace(A &&... a) { return *new (raw[n++]) T(std::forward<A>(a)...); }
    template <class... A> int count(A &&...) { return (int)sizeof...(A); }
    template <class F, class... A> T &lead(F f, A &&... a) { return *new (raw[n++]) T(f + 100, std::forward<A>(a)...); }
    template <class... A> T &twice(A... a) { emplace(a...); return emplace(a...); }
    template <class U, class... A> static U make(A &&... a) { return U(std::forward<A>(a)...); }
};
struct Hold { Cnt c; int k; Hold(Cnt x, int y) : c(std::move(x)), k(y) {} Hold(const Cnt &x, const Cnt &y, Cnt &&z) : c(x.v + y.v + z.v), k(-1) {} };
int main() {
    Box<Item> b; Box<Item, char> bc; Box<Hold> h;
    b.emplace(); b.emplace(1); b.emplace(2, 3L); b.emplace(4, 5L, 6.5); b.emplace(1, 2, 3L, 4.5); b.emplace(1, 2, 3, 4L, 5.5);
    bc.lead(1); bc.lead(2, 3L); bc.lead(4, 5L, 6.5); bc.twice(7, 8L);
    Cnt c1(1), c2(2);
    h.emplace(c1, 5); h.emplace(std::move(c1), 6); h.emplace(Cnt(3), 7); h.emplace(c2, c2, Cnt(4));
    int cnt = b.count() * 1000 + b.count(1) * 100 + b.count(1, 2.0, 'c', "s") * 10 + bc.count(c1, c2, 3, 4, 5);
    std::printf("%d %d %d %ld %d %g %d %g %d %g\n", b[0].a, b[1].a, b[2].a, b[2].b, b[3].a, b[3].c, b[4].a, b[4].c, b[5].a, b[5].c);
    std::printf("%d %d %ld %d %g %d %d %d %d %d %d %d %d %d %d\n", bc[0].a, bc[1].a, bc[1].b, bc[2].a, bc[2].c, bc[3].a, bc[4].a, bc.n, h[0].c.v, h[1].c.v, h[2].c.v, h[3].c.v, cnt, cp, mv);
    return 0;
}
