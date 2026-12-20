#include <cstdio>
static int made, conv;
struct W {
    int v;
    template <class T> W(const T &t) : v((int)t.k) { made++; }
    W(const W &o) : v(o.v) {}
};
bool operator<(const W &a, const W &b) { return a.v < b.v; }
struct Key { int k; };
struct Num {
    int n;
    Num(int x) : n(x) {}
    operator int() const { conv++; return n; }
};
struct Str { int s; Str(int x) : s(x) {} bool operator<(const Str &o) const { return s < o.s; } };
template <class A, class B> struct P {
    A first; B second;
    P(const A &a, const B &b) : first(a), second(b) {}
};
template <class A, class B> bool operator<(const P<A, B> &x, const P<A, B> &y) {
    return x.first < y.first || (!(y.first < x.first) && x.second < y.second);
}
template <class A, class B> bool mixed(const P<A, B> &x, int lit) { return x.first < lit || lit < x.second; }
int main() {
    Key k1 = { 1 }, k2 = { 2 };
    P<Key, int> a(k1, 5), b(k2, 0), c(k1, 6);
    int r1 = (a < b) * 100 + (b < a) * 10 + (a < c);
    int m1 = made;
    P<Num, Num> n1(Num(3), Num(4)), n2(Num(3), Num(5));
    int r2 = (n1 < n2) * 10 + (n2 < n1);
    int c1 = conv;
    P<Str, P<Str, int> > s1(Str(1), P<Str, int>(Str(2), 3)), s2(Str(1), P<Str, int>(Str(2), 4));
    int r3 = (s1 < s2) * 10 + (s2 < s1);
    P<Num, Str> q(Num(7), Str(9));
    std::printf("%d m%d %d c%d %d %d %d\n", r1, m1, r2, c1, r3, mixed(q, 8), mixed(q, 9));
    return 0;
}
