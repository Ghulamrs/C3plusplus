#include <cstdio>
#include <new>
#include <string>
#include <utility>
int cp = 0, mv = 0, gone = 0;
struct Cnt { int v; Cnt(int x) : v(x) {} Cnt(const Cnt &o) : v(o.v + 10) { cp++; } Cnt(Cnt &&o) : v(o.v + 100) { o.v = -1; mv++; } ~Cnt() { gone++; } };
struct Two { Two(int x, long y) : a(x), b(y) {} int a; long b; };
struct Four { Four(char c, short s, long long l, double d) : sum(c + s + l + d) {} double sum; };
struct Refs { Refs(int &r, const int &c, int &&x) : v(r * 100 + c * 10 + x) { r++; } int v; };
struct Objs { Objs(Cnt a, const Cnt &b, Cnt &&c) : v(a.v * 10000 + b.v * 100 + c.v) {} int v; };
struct Strs { Strs(const std::string &a, std::string b, const char *c) : s(a + b + c) {} std::string s; };
struct Dflt { Dflt(int a, int b = 20, int c = 300) : v(a + b + c) {} int v; };
struct Conv { Conv(double d, long long l) : v((long long)d * 1000 + l) {} long long v; };
template <class T, class... A> T *make(void *at, A &&... a) { return new (at) T(std::forward<A>(a)...); }
template <class T, class... A> T *plain(void *at, A... a) { return new (at) T(a...); }
template <class T, class... A> T *moved(void *at, A... a) { return new (at) T(std::move(a)...); }
int main() {
    alignas(16) char b[8][64];
    int r = 1; const int c = 2; Cnt x(1), y(2), z(3); std::string s("ab");
    Two *t = make<Two>(b[0], 3, 40L); Four *f = make<Four>(b[1], 'a', (short)2, 3LL, 0.5); Refs *rf = make<Refs>(b[2], r, c, 3);
    Objs *o = make<Objs>(b[3], x, y, std::move(z)); Strs *st = make<Strs>(b[4], s, s, "cd"); Dflt *d2 = make<Dflt>(b[5], 1, 2), *d1;
    int dv = d2->v; d1 = make<Dflt>(b[5], 1); dv = dv * 1000 + d1->v; d1 = make<Dflt>(b[5], 1, 2, 3); dv += d1->v * 1000000;
    Conv *cv = make<Conv>(b[6], 7, 'A'); Two *p = plain<Two>(b[7], (short)5, 6); long pb = p->b; Objs *m = moved<Objs>(b[7], x, y, x);
    std::printf("%d %ld %g %d %d %d %s %d %lld %ld %d %d\n", t->a, t->b, f->sum, rf->v, r, o->v, st->s.c_str(), dv, cv->v, pb, m->v, z.v);
    std::printf("%d %d %d\n", cp, mv, gone);
    return 0;
}
