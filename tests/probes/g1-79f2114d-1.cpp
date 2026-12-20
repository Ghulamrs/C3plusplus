#include <cstdio>
#include <memory>
#include <utility>
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
template <class T, class A, class B> T *make2(A a, B b) { return new T(a, b); }
template <class T, class A> T *make1(A a) { return new T(a); }
enum class Op { Add, Mul = 7 };
enum Plain { P0, P5 = 5 };
struct Step {
    Op op; int n;
    Step(Op op, int n) : op(op), n(n) {}
    explicit Step(Op op) : op(op), n(100) {}
    Step() : op(Op::Add), n(-1) {}
    Step(int a, Op op, double d) : op(op), n(a + static_cast<int>(d * 2)) {}
    int apply(int x) const { return op == Op::Add ? x + n : x * n; }
};
struct Conv { int v; Conv(Op o) : v(static_cast<int>(o) * 3) {} };
int main() {
    std::unique_ptr<Step> a = make_owned<Step>(Op::Mul, 3), b = make_owned<Step>(Op::Add), c = make_owned<Step>(), d = make_owned<Step>(2, Op::Mul, 1.5);
    std::unique_ptr<Op> e = make_owned<Op>(Op::Mul);
    std::unique_ptr<long> f = make_owned<long>(P5);
    std::unique_ptr<double> g = make_owned<double>(3);
    std::unique_ptr<Conv> h = make_owned<Conv>(Op::Mul);
    std::unique_ptr<int> i = make_owned<int>();
    Step *p = make2<Step>(Op::Mul, 'a');
    Step *q = make1<Step>(Op::Mul);
    Op *r = make1<Op>(Op::Mul);
    std::printf("%d %d %d %d %d %ld %.1f %d %d %d %d %d\n", a->apply(5), b->apply(5), c->apply(5), d->apply(5), static_cast<int>(*e), *f, *g, h->v, *i, p->n, q->n, static_cast<int>(*r));
    delete p; delete q; delete r;
    return 0;
}
