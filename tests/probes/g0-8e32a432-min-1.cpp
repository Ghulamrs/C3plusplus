#include <cstdio>
#include <vector>
int copies = 0;
struct P { int a; P(int x) : a(x) {} P(const P &o) : a(o.a) { copies++; } };
int main() {
    std::vector<P> ps; ps.reserve(2); ps.push_back(P(7)); ps.push_back(P(8));
    copies = 0;
    int n = 0;
    for (P p : ps) { p.a += 1; n += p.a; }
    printf("%d %d %d\n", n, copies, ps[0].a);
    return 0;
}
