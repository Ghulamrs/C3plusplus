#include <cstdio>
#include <map>
#include <unordered_map>
#include <vector>
#include <string>
int live = 0;
struct Val { int n; std::string s; Val(int x = 9, const std::string &t = "dflt") : n(x), s(t) { live++; } Val(const Val &o) : n(o.n), s(o.s) { live++; } ~Val() { live--; } };
struct Lit { double d; const char *a; const char *b; Lit(double x = 0.5, const char *p = "left", const char *q = "right") : d(x), a(p), b(q) {} };
struct Thrower { int v; Thrower(int x = 0, Val guard = Val(1, "g")) : v(x) { if (x == 0) throw 42; } };
template <class M> int fill(M &m) { m[1].n += 1; m[2]; m[1].n += 1; return m[1].n * 100 + m[2].n + (int)m[2].s.size() * 1000; }
template <class T> struct Opt {
    bool has; T v;
    Opt() : has(false), v(T()) {}
    T orDefault() const { return has ? v : T(); }
    T *alloc() const { return new T(); }
    int tryMake() const { try { T t = T(); (void)t; return 0; } catch (int e) { return e + live; } }
    void assign() { v = T(); has = true; }
};
int main() {
    {
        std::map<int, Val> m; std::unordered_map<int, Val> u;
        printf("%d %d\n", fill(m), fill(u));
        std::vector<Val> vv(3); std::vector<Lit> vl(2);
        vv.resize(5); vl.resize(4);
        printf("%d %s %g %s %s %d\n", vv[4].n, vv[0].s.c_str(), vl[3].d, vl[0].a, vl[3].b, live);
        Opt<Val> o; Opt<Lit> l; Opt<Thrower> *t = 0;
        Val *p = o.alloc(); Lit *q = l.alloc();
        o.assign(); l.assign();
        int od = o.orDefault().n;
        printf("%d %s %s %g %d %s %d\n", od, o.v.s.c_str(), l.orDefault().a, l.v.d, p->n, q->b, live);
        delete p; delete q;
        int before = live;
        try { Opt<Thrower> bad; t = &bad; } catch (int e) { printf("caught %d %d\n", e, live - before); }
        (void)t;
    }
    printf("%d\n", live);
    return 0;
}
