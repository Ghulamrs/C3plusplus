// `C<T>{a}` in a template: a temporary, a base and a member of a class over the parameter, list-initialised ([dcl.init.list]/3) -
// by its constructor, by its std::initializer_list one where it has one, and an aggregate by its members.
#include <cstdio>
#include <initializer_list>
template <class T> struct One { T t; One(T a) : t(a) {} };
template <class T> struct Two { T a; int b; Two(T x, int y) : a(x), b(y) {} ~Two() { std::printf("~%d ", b); } };
template <class T> struct List { int n; List(T) : n(1) {} List(std::initializer_list<T> l) : n(10 + static_cast<int>(l.size())) {} };
template <class T> struct Agg { T x; T y; };
template <class T> int one(T a) { return static_cast<int>(One<T>{a}.t) * 2; }
template <class T> int two(T a) { return Two<T>{a, 5}.b + static_cast<int>(Two<T>{a, 6}.a); }
template <class T> int list(T a) { return List<T>{a}.n * 100 + List<T>(a).n; }
template <class T> T agg(T a) { return Agg<T>{a, a}.y; }
template <class T> struct Base : One<T> { Base(T a) : One<T>{a} {} };
template <class T> struct Member { One<T> m; int k; Member(T a) : m{a}, k{3} {} };
template <class T> struct Lists : List<T> { List<T> l; Lists(T a) : List<T>{a}, l{a, a} {} };
int main() {
    std::printf("%d %d %d\n", one(7), one(2.5), one('a'));
    std::printf("%d\n", two(4));
    std::printf("%d\n", two(2.5));
    std::printf("%d %d\n", list(3), list(1.5));
    std::printf("%d %g\n", agg(3), agg(1.5));
    Base<int> b(8);
    Base<double> d(8.25);
    Member<short> m(4);
    Lists<int> l(2);
    std::printf("%d %g %d %d %d %d\n", b.t, d.t, m.m.t, m.k, l.n, l.l.n);
    return 0;
}
