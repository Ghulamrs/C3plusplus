// cx-mend10: braced members, bases and temporaries over T that do not narrow, beside the refusals of template-subst-braced-*-refused.
extern "C" int printf(const char *, ...);
struct Q { int v; Q(int x) : v(x) {} };
struct R { double v; R(double x, const int &y) : v(x + y) {} };
template <class T> struct A { Q q; A(T a) : q{a} {} };
template <class T> struct B : Q { R r; B(T a) : Q{a}, r{1.5, a} {} };
template <class T> struct C { T t; C(T a) : t{a} {} };
template <class T> struct D : C<T> { C<T> c; D(T a) : C<T>{a}, c{a} {} };
template <class T> int f(T a) { return Q{a}.v + static_cast<int>(C<T>{a}.t); }
int main() {
    A<int> a(1); A<char> b(2); B<int> c(3); B<short> d(4); D<double> e(2.5); D<int> g(6);
    printf("%d %d %d %d %d %d\n", a.q.v, b.q.v, c.v, static_cast<int>(c.r.v * 2), d.v, static_cast<int>(d.r.v * 2));
    printf("%d %d %d %d %d %d\n", static_cast<int>(e.t * 2), static_cast<int>(e.c.t * 2), g.t, g.c.t, f(7), f('a'));
    return 0;
}
