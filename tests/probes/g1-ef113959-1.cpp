#include <cstdio>
#include <memory>
#include <utility>
int ctors = 0, copies = 0, moves = 0, dtors = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) { ++ctors; }
    Tr(const Tr &o) : v(o.v) { ++copies; }
    Tr(Tr &&o) : v(o.v) { ++moves; o.v = -1; }
    ~Tr() { ++dtors; }
};
struct CopyOnly {
    int v;
    CopyOnly(int x = 0) : v(x) { ++ctors; }
    CopyOnly(const CopyOnly &o) : v(o.v) { ++copies; }
    ~CopyOnly() { ++dtors; }
};
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
struct Binary {
    int op; Tr l, r;
    Binary(int op, Tr l, Tr r) : op(op), l(std::move(l)), r(std::move(r)) {}
};
struct Mixed {
    Tr a; CopyOnly b; int c;
    Mixed(Tr a, const Tr &ref, CopyOnly b, Tr &&rr) : a(std::move(a)), b(b), c(ref.v + rr.v) {}
};
static void show(const char *what) { std::printf("%s ctors=%d copies=%d moves=%d dtors=%d\n", what, ctors, copies, moves, dtors); }
int main() {
    {
        Tr l(1), r(2);
        const Tr cl(3);
        std::unique_ptr<Binary> a = make_owned<Binary>(5, std::move(l), std::move(r));
        show("moved");
        std::unique_ptr<Binary> b = make_owned<Binary>(6, l, cl);
        show("lvalues");
        std::unique_ptr<Binary> c = make_owned<Binary>(7, Tr(8), Tr(10));
        show("prvalue+const xvalue");
        CopyOnly co(4);
        std::unique_ptr<Mixed> d = make_owned<Mixed>(std::move(l), r, std::move(co), Tr(9));
        show("mixed");
        std::printf("%d %d %d %d %d %d %d %d\n", a->l.v, a->r.v, b->l.v, b->r.v, c->l.v, c->r.v, d->b.v, d->c);
    }
    show("end");
    return 0;
}
