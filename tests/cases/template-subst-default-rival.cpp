// A constructor taking a default argument is a candidate where a template's `new T(a)`, local, temporary or cast gives
// fewer arguments ([over.match.viable]/2): under -templates=subst the made body chose the other one before cx-mend3b.
#include <cstdio>
struct Over {
    Over(int a, long b = 7) : w(1), v(static_cast<int>(a + b)) {}
    Over(int a, long b, int c, int d = 5) : w(2), v(static_cast<int>(a + b + c + d)) {}
    Over(double a) : w(3), v(static_cast<int>(a)) {}
    int w, v;
};
template <class T, class A> int made(A a) { T *p = new T(a); int r = p->w * 1000 + p->v; delete p; return r; }
template <class T, class A, class B, class C> int made3(A a, B b, C c) { T *p = new T(a, b, c); int r = p->w * 1000 + p->v; delete p; return r; }
template <class T, class A> int local(A a) { T t(a); return t.w * 1000 + t.v; }
template <class T, class A> int temporary(A a) { return T(a).w; }
template <class T, class A> int cast(A a) { return static_cast<T>(a).w; }
struct Pick {
    int f(int a, int b = 2) const { return a * 10 + b; }
    int f(double) const { return -1; }
};
template <class P, class A> int member(const P &p, A a) { return p.f(a); }
int main() {
    std::printf("%d %d %d\n", made<Over>(1), made<Over>(2.5), made3<Over>(1, 2L, 3));
    std::printf("%d %d %d %d\n", local<Over>(1), local<Over>(2.5), temporary<Over>(1), temporary<Over>(2.5));
    std::printf("%d %d\n", cast<Over>(1), cast<Over>(2.5));
    Pick p;
    std::printf("%d %d\n", member(p, 3), member(p, 3.5));
    return 0;
}
