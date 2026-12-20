#include <cstdio>
int cp = 0, mv = 0;
struct V { int v; V(int x = 0) : v(x) {} V(const V &o) : v(o.v) { cp++; } V(V &&o) : v(o.v) { mv++; } };
struct In { V v; };
static V sink(V v) { return v; }
int main() {
    In t; const In &ct = t;
    V c = sink(t.v);
    int c1 = cp;
    V e = sink(ct.v);
    int c2 = cp - c1;
    V d = sink(static_cast<V &&>(t.v));
    std::printf("%d %d %d\n", c1, c2, cp - c1 - c2);
    return 0;
}
