// cx-m87au: `T x = T();` of a trivially copied class in a made body - x is the value-initialised temporary's bytes, the default
// constructor called where the class has one, a member's own initialiser run; its copy is asked and elided ([class.copy]/31).
#include <stdio.h>

struct Plain { int a; double b; };
struct Count { int n; int step; Count(); };
Count::Count() : n(7), step(2) { printf("Count()\n"); }
struct Init { int count = 3; bool used = false; };

template <class T> T local() { T x = T(); return x; }
template <class T> int first() { T x = T(); x.a += 4; return x.a; }
template <class T> int steps(int k) { const T c = T(); return c.n * k + c.step; }
template <class T> struct Box {
    int k;
    T held() const { T v = T(); return v; }
    int twice() const { T v = T(); return v.count * 2 + k; }
};

int main() {
    Plain p = local<Plain>();
    Count c = local<Count>();
    Init i = local<Init>();
    printf("%d %g %d %d %d %d\n", p.a, p.b, c.n, c.step, i.count, i.used);
    printf("%d %d\n", first<Plain>(), steps<Count>(3));
    Box<Init> b = { 5 };
    Box<Count> d = { 1 };
    printf("%d %d %d\n", b.held().count, b.twice(), d.held().step);
    return 0;
}
