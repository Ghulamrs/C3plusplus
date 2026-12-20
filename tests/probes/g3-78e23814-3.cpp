#include <cstdio>
#include <utility>
int cp = 0, mv = 0, dt = 0;
struct Triv { int a, b; int sum() const { return a + b; } void bump(Triv &o) { o.a += a; } Triv with(int k) const { Triv t = { a + k, b }; return t; } };
struct Res { int v; Res(int x) : v(x) {} Res(const Res &o) : v(o.v) { cp++; } Res(Res &&o) : v(o.v) { o.v = 0; mv++; } ~Res() { dt++; } int take() { int t = v; v = 0; return t; } void into(Res &o) { o.v += v; } };
template <class T> struct Box {
    T held;
    Box(T t) : held(t) {}
    template <class F> int viaMove(F f) { return T(std::move(f)).sum(); }
    template <class F> void bumpMove(F f) { T(std::move(f)).bump(held); }
    template <class F> int chain(F f, int k) { return T(std::move(f)).with(k).sum(); }
    template <class F> int fwd(F &&f) { return T(std::forward<F>(f)).sum(); }
};
template <class T> struct Sink {
    T acc;
    Sink() : acc(0) {}
    template <class F> int viaMove(F f) { return T(std::move(f)).take(); }
    template <class F> void pour(F f) { T(std::move(f)).into(acc); }
    template <class F> int both(F f, F g) { return T(std::move(f)).take() * 100 + T(std::move(g)).take(); }
};
int main() {
    Triv t = { 3, 4 }, u = { 10, 20 };
    Box<Triv> b(t);
    int r0 = b.viaMove(u); b.bumpMove(u); int r1 = b.held.a, r2 = b.chain(u, 5), r3 = b.fwd(u), r4 = b.fwd(Triv(t));
    int r5, r6, r7, c1, m1, d1;
    {
        Sink<Res> s; Res x(7), y(9);
        r5 = s.viaMove(x); s.pour(y); s.pour(Res(1)); r6 = s.acc.v; r7 = s.both(x, y);
        c1 = cp; m1 = mv; d1 = dt;
    }
    std::printf("%d %d %d %d %d %d %d %d\n", r0, r1, r2, r3, r4, r5, r6, r7);
    std::printf("%d %d %d\n", c1 + m1 - d1, cp, dt - cp - mv);
    return 0;
}
