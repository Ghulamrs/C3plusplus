#include <cstdio>
#include <memory>
#include <string>
int made = 0, gone = 0;
struct Obj { int v; Obj(int x) : v(x) { made++; } virtual ~Obj() { gone++; } virtual int id() const { return v; } };
struct Sub : Obj { Sub(int x) : Obj(x * 2) {} ~Sub() { gone += 10; } int id() const { return v + 1; } };
struct Pod { double d; char c; };
int main() {
    long c1, c2, c3;
    {
        std::shared_ptr<Obj> a(new Obj(3)), b(new Sub(4)), n(static_cast<Obj *>(0)), e;
        std::shared_ptr<Sub> s(new Sub(5));
        std::shared_ptr<Obj> up(s), cp(a);
        std::shared_ptr<const Pod> p(new Pod());
        std::shared_ptr<std::string> str(new std::string("hello"));
        std::shared_ptr<long long> ll(new long long(1LL << 40));
        std::shared_ptr<double> d(new double);
        *d = 2.5;
        c1 = a.use_count(); c2 = s.use_count(); c3 = n.use_count() + e.use_count();
        a.reset(); e = b; b.reset(new Obj(6));
        std::printf("%d %d %d %d %g %d %s %lld %g %d %d\n", cp->id(), up->id(), e->id(), b->id(), p->d, (int)p->c, str->c_str(), *ll, *d, n ? 1 : 0, (int)(a.get() == 0));
    }
    std::printf("%ld %ld %ld %d %d\n", c1, c2, c3, made, gone);
    return 0;
}
