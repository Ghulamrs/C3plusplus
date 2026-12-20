#include <cstdio>
#include <memory>
struct B { int v; B() : v(1) {} virtual ~B() {} };
struct D : B { D() { v = 2; } };
struct X { int w; X() : w(9) {} };
static int pick(std::shared_ptr<B> p) { return p->v; }
static int pick(std::shared_ptr<X> p) { return 100 + p->w; }
static int take(std::shared_ptr<const D> p) { return p->v * 10; }
int main() {
    std::shared_ptr<D> d(new D);
    std::shared_ptr<X> x(new X);
    std::shared_ptr<B> b = d;
    const int a = pick(d), c = pick(x), e = take(d);
    const int f = pick(std::move(x));
    std::printf("%d %d %d %d %ld %d\n", a, c, e, f, d.use_count(), x ? 1 : 0);
    b = std::shared_ptr<D>(new D);
    std::printf("%d %ld\n", b->v, d.use_count());
}
