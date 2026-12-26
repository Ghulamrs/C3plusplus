// cx-m87by: a local of a class over the parameters built from a braced list - [dcl.init.aggr] and [dcl.init.list] under the binding.
#include <cstdio>

template <int N> struct From { int v; };
template <class T> struct Box { T v; int n; };
template <class T> struct Three { T a; T b; T c; };
template <class T> struct Wrap { Box<T> in; int tail; };
template <class T> struct Pointed { T *at; int n; };
// One specialization is no aggregate: the same braces reach its constructor.
template <> struct Box<long> {
    long v; int n;
    Box(long a, int b) : v(a * 10), n(b * 10) {}
};

template <int N> static From<N> make() { From<N> f = { 1 }; return f; }
template <class T> static int both(T a) { Box<T> f = { a, 2 }; return f.n + static_cast<int>(f.v); }
template <class T> static int direct(T a) { Box<T> f{ a, 4 }; return f.n + static_cast<int>(f.v); }
template <class T> static int fewer(T a) { Three<T> t = { a }; return static_cast<int>(t.a) * 100 + static_cast<int>(t.b) * 10 + static_cast<int>(t.c); }
template <class T> static int none(T a) { Three<T> t = {}; Three<T> u{}; return static_cast<int>(t.a + t.b + t.c + u.a + u.b + u.c + a); }
template <class T> static int nested(T a) { Wrap<T> w = { { a, 5 }, 6 }; return static_cast<int>(w.in.v) + w.in.n * 10 + w.tail * 100; }
template <class T> static int elided(T a) { Wrap<T> w = { a, 7, 8 }; return static_cast<int>(w.in.v) + w.in.n * 10 + w.tail * 100; }
template <class T> static int widened(T) { Box<T> f = { 'a', 1 }; return f.n + static_cast<int>(f.v); }
template <class T> static int pointed(T a) { Pointed<T> p = { &a, 3 }; *p.at = *p.at + 1; return static_cast<int>(a) + p.n; }

int main() {
    std::printf("%d %d %d\n", make<1>().v, make<2>().v, make<300>().v);
    std::printf("%d %d %d\n", both(3), both('\4'), both(2.5));
    std::printf("%d %d\n", both(3L), direct(3L));
    std::printf("%d %d %d\n", direct(3), direct('\4'), direct(1.5f));
    std::printf("%d %d\n", fewer(7), fewer('\2'));
    std::printf("%d %d\n", none(1), none(2.0));
    std::printf("%d %d\n", nested(1), nested('\2'));
    std::printf("%d %d\n", elided(3), elided(4.0));
    std::printf("%d %d\n", widened(0), widened(0.0));
    std::printf("%d %d\n", pointed(5), pointed('\6'));
    return 0;
}
