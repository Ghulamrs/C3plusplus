#include <cstdio>
static int copy, dtor;
struct K { int v; K(int x) : v(x) {} K(const K &o) : v(o.v) { copy++; } ~K() { dtor++; } };
struct Counter {
    int n_;
    Counter() : n_(0) {}
    template <class... A> int add(int by, A... a) { n_ += by + (int)sizeof...(a); return n_; }
    template <class... A> int sum(const A &... a) { return first(a...); }
    int first() { return 0; }
    template <class H, class... R> int first(const H &h, const R &... r) { return (int)h + first(r...); }
    template <class... A> static int stat(A...) { return (int)sizeof...(A); }
    template <class... A> int fwd(A &&... a) { return add(1, static_cast<A &&>(a)...); }
};
int main() {
    Counter c; K k(5);
    int a = c.add(2), b = c.add(3, 'x'), d = c.add(4, 1, 2.5), e = c.add(1, k, k);
    int s = c.sum(1, 2L, 'a'), t = Counter::stat(), u = Counter::stat(k, 1), f = c.fwd(1, 2, 3);
    std::printf("%d %d %d %d %d %d %d %d %d cp%d\n", a, b, d, e, s, t, u, f, c.n_, copy);
    return 0;
}
