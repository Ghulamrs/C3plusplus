#include <cstdio>
static int alive = 0;
struct M {
    int v;
    M() : v(7) { alive++; }
    M(int x) : v(x) { alive++; }
    ~M() { alive--; std::printf("~M%d ", v); }
};
struct Agg { int a; M m; };
struct Wide { int a; M m; long w; };
struct Built { int a; M m; Built() : a(4) {} Built(int x, int y) : a(x), m(y) {} };
Agg empty() { return {}; }
Agg one() { return { 3 }; }
Agg both() { return { 5, M(6) }; }
Wide wide(bool full) {
    if (full) return { 1, M(2), 3 };
    return {};
}
Built built(bool two) {
    if (two) return { 8, 9 };
    return {};
}
int main() {
    {
        Agg e = empty(), o = one(), b = both();
        std::printf("%d %d | %d %d | %d %d | %d\n", e.a, e.m.v, o.a, o.m.v, b.a, b.m.v, alive);
    }
    std::printf("\n");
    {
        Wide f = wide(true), z = wide(false);
        Built p = built(true), q = built(false);
        std::printf("%d %d %ld | %d %d %ld | %d %d | %d %d | %d\n", f.a, f.m.v, f.w, z.a, z.m.v, z.w, p.a, p.m.v, q.a, q.m.v, alive);
    }
    std::printf("\n%d\n", alive);
}
