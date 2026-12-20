#include <cstdio>
int tc = 0;
struct Any { int v; Any(int x) : v(x) {} Any(const Any &o) : v(o.v) {} template <class U> Any(const U &u) : v(u.v + 1000) { tc++; } };
struct Der : Any { Der(int x) : Any(x) {} };
int get(const Any &a) { return a.v; }
int main() {
    Der d(4);
    int r = get(d);
    const Any &ref = d;
    printf("%d %d %d\n", r, ref.v, tc);
    return 0;
}
