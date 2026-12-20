#include <cstdio>
#include <utility>
int made = 0, cp = 0, mv = 0, gone = 0, order = 0;
struct Str { int id, at; Str(const char *c) : id(c[0]), at(++order) { made++; } Str(const Str &o) : id(o.id + 1000), at(o.at) { cp++; } Str(Str &&o) : id(o.id + 2000), at(o.at) { mv++; } ~Str() { gone++; } };
struct Wrap { int id; Wrap(int x) : id(x) { made++; } Wrap(const Wrap &o) : id(o.id + 100) { cp++; } ~Wrap() { gone++; } };
struct Exp { int v; explicit Exp(int x) : v(x) {} };
struct Thrower { Thrower(Str a, Str b, int k) : v(a.id + b.id) { if (k < 0) throw k; } int v; };
struct Two { Two(Str a, Wrap b) : v(a.id * 10 + b.id), first(a.at) {} int v, first; };
struct Refs { Refs(const Str &a, Str &&b, const Wrap &c) : v(a.id + b.id + c.id) {} int v; };
struct Dbl { Dbl(double d, long long l, bool b) : v(d + l + b) {} double v; };
struct FromExp { FromExp(Exp e, int k) : v(e.v + k) {} int v; };
template <class T, class... A> T *make(A &&... a) { return new T(std::forward<A>(a)...); }
template <class T, class... A> T *copyMake(A... a) { return new T(a...); }
template <class T> struct Fac { template <class A, class B> T *two(A &&a, B &&b) { return new T(std::forward<A>(a), std::forward<B>(b)); } };
int main() {
    int r[9]; int alive;
    {
        Two *t1 = make<Two>("a", 5), *t2 = copyMake<Two>("b", 6), *t3 = Fac<Two>().two("c", 'd'); Str ls("e");
        Two *t4 = make<Two>(ls, 7), *t5 = make<Two>(std::move(ls), Wrap(8));
        Refs *r1 = make<Refs>("f", "g", 9); Dbl *d1 = make<Dbl>(1, 2, 3), *d2 = make<Dbl>('a', 2.9, 0.5); FromExp *fe = make<FromExp>(Exp(4), 'a');
        int caught = 0; try { make<Thrower>("h", "i", 1); make<Thrower>("j", "k", -3); } catch (int e) { caught = e; }
        r[0] = t1->v; r[1] = t2->v; r[2] = t3->v; r[3] = t4->v; r[4] = t5->v; r[5] = r1->v; r[6] = (int)(d1->v * 10 + d2->v); r[7] = fe->v; r[8] = caught;
        delete t1; delete t2; delete t3; delete t4; delete t5; delete r1; delete d1; delete d2; delete fe;
    }
    alive = made + cp + mv - gone;
    for (int i = 0; i < 9; i++) std::printf("%d ", r[i]);
    std::printf("\n%d %d %d\n", made, alive, order);
    return 0;
}
