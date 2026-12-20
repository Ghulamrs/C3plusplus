#include <cstdio>
int copies = 0;
struct Num { int n; Num(int x = 0) : n(x) {} Num(const Num &o) : n(o.n) { copies++; } };
Num operator+(const Num &a, const Num &b) { return Num(a.n + b.n); }
Num &operator+=(Num &a, const Num &b) { a.n += b.n; return a; }
int main() {
    Num a(5), b(2);
    int r1 = (a + b).n;
    int c1 = copies;
    a += b;
    int c2 = copies;
    (a += b) += b;
    printf("%d %d %d %d %d\n", r1, a.n, c1, c2, copies);
    return 0;
}
