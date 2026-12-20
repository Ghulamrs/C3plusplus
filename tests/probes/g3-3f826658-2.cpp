#include <cstdio>
#include <utility>
int lref = 0, cref = 0, rref = 0, cp = 0, mv = 0;
struct V { int v; V(int x = 0) : v(x) {} V(const V &o) : v(o.v) { cp++; } V(V &&o) : v(o.v) { o.v = -9; mv++; } };
struct In { V v; int k; }; struct Mid { In in; In *pin; const In cin; Mid() : cin() {} }; struct Top { Mid mid; Mid &rmid; Top() : rmid(mid) {} };
static int f(V &) { return ++lref; }
static int f(const V &) { return ++cref * 10; }
static int f(V &&) { return ++rref * 100; }
static int g(int &) { return 1; }
static int g(const int &) { return 2; }
static int g(int &&) { return 3; }
static V sink(V v) { return v; }
static Mid makeMid() { return Mid(); }
struct User {
    template <class R> int run(const R &r) const {
        Top t; t.mid.pin = &t.mid.in; t.mid.in.v.v = r.k; const Top &ct = t; Mid arr[2];
        int a = f(t.mid.in.v) + f(ct.mid.in.v) + f(t.mid.cin.v) + f(t.rmid.in.v) + f(t.mid.pin->v) + f(arr[1].in.v) + f(std::move(t.mid.in.v)) + f(makeMid().in.v);
        int b = g(t.mid.in.k) * 1000 + g(ct.mid.in.k) * 100 + g(t.mid.cin.k) * 10 + g(makeMid().in.k);
        V c = sink(t.mid.in.v), d = sink(std::move(t.mid.in.v)), e = sink(ct.mid.in.v);
        return a + b * 1000 + c.v + d.v + e.v;
    }
};
struct K { int k; };
int main() {
    User u; K k = { 4 };
    int r = u.run(k);
    std::printf("%d %d %d %d %d %d\n", r, lref, cref, rref, cp, mv > 0);
    return 0;
}
