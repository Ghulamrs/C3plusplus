#include <cstdio>
int copies = 0;
struct Num { int n; Num(int x = 0) : n(x) {} Num(const Num &o) : n(o.n) { copies++; } };
Num operator+(const Num &a, const Num &b) { return Num(a.n + b.n); }
Num operator-(Num a, Num b) { return Num(a.n - b.n); }
Num &operator+=(Num &a, const Num &b) { a.n += b.n; return a; }
bool operator!(const Num &a) { return a.n == 0; }
struct Shift { int n; Shift operator<<(int k) const { Shift s = {n << k}; return s; } int operator[](const Shift &o) const { return n + o.n; } int operator()(const Shift &o) const { return n - o.n; } };
template <class A, class B> struct Two { A first; B second; };
template <class A, class B> int sum(const Two<A, B> &a, const Two<A, B> &b) { return (a.first + b.first).n + (a.second - b.second).n; }
template <class A, class B> int acc(Two<A, B> &a, const Two<A, B> &b) { a.first += b.first; (a.first += b.first) += b.first; return a.first.n; }
template <class A, class B> int logic(const Two<A, B> &a, const Two<A, B> &b) { return (!a.first); }
template <class A, class B> int odd(const Two<A, B> &a, const Two<A, B> &b) { return (a.second << 2).n + a.second[b.second] * 100 + a.second(b.second) * 10000; }
int main() {
    Two<Num, Num> a = {Num(5), Num(9)}, b = {Num(2), Num(3)};
    Shift s3 = {3}, s1 = {1};
    Two<Num, Shift> c = {Num(0), s3}, d = {Num(4), s1};
    int r1 = sum(a, b), r2 = acc(a, b), r3 = logic(a, b), r4 = logic(c, d), r5 = odd(c, d);
    printf("%d %d %d %d %d %d\n", r1, r2, r3, r4, r5, copies);
    return 0;
}
